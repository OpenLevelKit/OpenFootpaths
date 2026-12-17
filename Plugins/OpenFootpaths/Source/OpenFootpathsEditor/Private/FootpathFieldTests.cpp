#include "OpenFootpathField.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FootpathWalkerComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace
{
const FVector Base(5720, -4180, 640);

AOpenFootpathField* SpawnField()
{
    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    if (!World) return nullptr;
    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags = RF_Transient;
    return World->SpawnActor<AOpenFootpathField>(Base, FRotator::ZeroRotator, Spawn);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFootpathWalkerTest, "OpenFootpaths.Runtime.Walker",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFootpathWalkerTest::RunTest(const FString&)
{
    auto* Field = SpawnField();
    if (!TestNotNull(TEXT("Field"), Field)) return false;
    ON_SCOPE_EXIT { Field->Destroy(); };
    TestTrue(TEXT("Configure"), Field->Configure({}));
    auto* Walker = NewObject<UFootpathWalkerComponent>(Field);
    Walker->Field = Field;
    Walker->RadiusCm = 20;
    const auto At = [](double X) { return Base + FVector(X, 5, 12); };
    TestFalse(TEXT("First contact"), Walker->SubmitContact(At(-780)));
    TestFalse(TEXT("Idle"), Walker->SubmitContact(At(-780)));
    TestTrue(TEXT("Ground"), Walker->SubmitContact(At(-680)));
    TestFalse(TEXT("Teleport"), Walker->SubmitContact(At(-300)));
    TestFalse(TEXT("Jump"), Walker->SubmitContact(At(-200), false));
    TestFalse(TEXT("Land"), Walker->SubmitContact(At(-120)));
    TestFalse(TEXT("Exit"), Walker->SubmitContact(At(1280)));
    TestFalse(TEXT("Reenter"), Walker->SubmitContact(At(50)));
    TestTrue(TEXT("Ground again"), Walker->SubmitContact(At(150)));
    FFootpathSample Sample;
    for (double Gap : {-550., -190., -20.})
        TestTrue(TEXT("Continuity broken"), Field->SampleGround(At(Gap), Sample) && Sample.Trips == 0);
    for (double Mark : {-720., 100.})
    {
        TestTrue(TEXT("Known contact"), Field->SampleGround(At(Mark), Sample));
        TestEqual(TEXT("Full centered trip"), Sample.Trips, 1.f);
        TestEqual(TEXT("Float height in world cm"), Sample.GroundZ, Base.Z + 12, 1.e-5);
    }
    TestFalse(TEXT("Out of bounds"), Field->SampleGround(At(-1281), Sample));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFootpathSaveTest, "OpenFootpaths.Runtime.Persistence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFootpathSaveTest::RunTest(const FString&)
{
    auto* Field = SpawnField();
    if (!TestNotNull(TEXT("Field"), Field)) return false;
    ON_SCOPE_EXIT { Field->Destroy(); };
    FFootpathSettings Settings;
    Settings.Resolution = FIntPoint(100, 64);
    Settings.FullWearTrips = 25;
    Settings.HalfLifeSeconds = 30;
    const FVector A = Base + FVector(-400, 5, 0), B = Base + FVector(405, 5, 40);
    const FVector Block = Base + FVector(0, -150, 0);
    TestTrue(TEXT("Setup"), Field->Configure(Settings) && Field->ExcludeDisk(Block, 50) &&
        Field->RecordSegment(A, B, 35, 12) && Field->Regrow(30));
    FFootpathSnapshot Snapshot = Field->MakeSnapshot();
    if (!TestTrue(TEXT("Sparse"), Snapshot.Cells.Num() > 10 && Snapshot.Cells.Num() < 900)) return false;
    TArray<uint8> Bytes;
    {
        FMemoryWriter Writer(Bytes);
        FObjectAndNameAsStringProxyArchive Save(Writer, false);
        Save.ArIsSaveGame = true;
        FFootpathSnapshot::StaticStruct()->SerializeItem(Save, &Snapshot, nullptr);
        TestFalse(TEXT("Saved"), Save.IsError());
    }
    FFootpathSnapshot Loaded;
    {
        FMemoryReader Reader(Bytes);
        FObjectAndNameAsStringProxyArchive Load(Reader, false);
        Load.ArIsSaveGame = true;
        FFootpathSnapshot::StaticStruct()->SerializeItem(Load, &Loaded, nullptr);
        TestFalse(TEXT("Loaded"), Load.IsError());
    }
    Field->SetActorLocation(Base + FVector(0, 3000, 0));
    Field->Configure({});
    if (!TestTrue(TEXT("Restore"), Field->RestoreSnapshot(Loaded))) return false;
    TestTrue(TEXT("Saved anchor"), Field->GetFieldCenter() == Base);
    FFootpathSample Sample;
    TestTrue(TEXT("Exclusion saved"), Field->SampleGround(Block, Sample) && Sample.bExcluded);
    TestTrue(TEXT("Half-life and gain"), Field->SampleGround(Base, Sample) &&
        Sample.Trips == 6 && FMath::IsNearlyEqual(Sample.Wear, 0.24f));
    TestTrue(TEXT("Route on slope"), Field->FindRoute(A, B).Num() >= 2);
    Loaded.Cells.Last().Index = 0;
    TestFalse(TEXT("No unordered records"), Field->RestoreSnapshot(Loaded));
    Loaded.Version = 2;
    TestFalse(TEXT("No future versions"), Field->RestoreSnapshot(Loaded));
    TestTrue(TEXT("Restore is atomic"), Field->SampleGround(Base, Sample) && Sample.Trips == 6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFootpathUploadTest, "OpenFootpaths.Runtime.DirtyUpload",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FFootpathUploadTest::RunTest(const FString&)
{
    auto* Field = SpawnField();
    if (!TestNotNull(TEXT("Field"), Field)) return false;
    ON_SCOPE_EXIT { Field->Destroy(); };
    Field->Configure({});
    UTexture2D* Mask = Field->GetOrCreateMask();
    if (!TestNotNull(TEXT("Transient mask"), Mask)) return false;
    TestTrue(TEXT("Linear G8"), !Mask->SRGB && Mask->GetPixelFormat() == PF_G8);
    TestEqual(TEXT("Idle upload"), Field->FlushMask(), 0);
    TestTrue(TEXT("Short segment"), Field->RecordSegment(Base, Base + FVector(20, 0, 0), 30));
    TestEqual(TEXT("Only the 8 by 6 footprint"), Field->FlushMask(), 48);
    TestEqual(TEXT("No repeats"), Field->FlushMask(), 0);
    FFootpathSettings Smaller;
    Smaller.Resolution = FIntPoint(64, 32);
    TestTrue(TEXT("Resize"), Field->Configure(Smaller));
    TestTrue(TEXT("Reallocated"), Field->GetOrCreateMask() != Mask && Field->GetOrCreateMask()->GetSizeX() == 64);
    return true;
}
#endif
