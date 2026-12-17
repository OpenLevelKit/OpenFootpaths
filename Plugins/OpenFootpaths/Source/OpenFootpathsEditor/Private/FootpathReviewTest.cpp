#include "OpenFootpathsToolset.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/SplineComponent.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFootpathReviewTest, "OpenFootpaths.Editor.KeepRoute",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFootpathReviewTest::RunTest(const FString&)
{
    using Tools = UOpenFootpathsToolset;
    if (!FParse::Param(FCommandLine::Get(), TEXT("FootpathTestSession")) || !FApp::IsUnattended())
    {
        AddInfo(TEXT("Run Tools/test_engine.ps1 in a new session to exercise transactions safely."));
        return true;
    }
    UWorld* World = Tools::ActiveWorld();
    if (!TestNotNull(TEXT("Editor world"), World) || !GEditor || GEditor->PlayWorld ||
        !Tools::GetFootpathCapture().CaptureId.IsEmpty() || GEditor->IsTransactionActive()) return false;
    const FVector BaseLocation(515, 255, 78);
    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags = RF_Transient;
    auto* Field = World->SpawnActor<AOpenFootpathField>(BaseLocation, FRotator::ZeroRotator, Spawn);
    if (!TestNotNull(TEXT("Field"), Field)) return false;
    ON_SCOPE_EXIT { Field->Destroy(); };
    Field->Configure({});
    const FString Id = Field->GetName();
    const FVector A = BaseLocation - FVector(800, 0, 0), B = BaseLocation + FVector(800, 0, 0);
    const FVector North = BaseLocation + FVector(0, 280, 0);
    const FVector South = BaseLocation - FVector(0, 280, 0);
    TestTrue(TEXT("Invalid walk fails"), !Tools::ReplayFootpath(Id, {A, B, B * 4}).Error.IsEmpty());
    TestEqual(TEXT("Invalid batch applied nothing"), Tools::SampleFootpath(Id, BaseLocation).Sample.Trips, 0.f);
    TestTrue(TEXT("Boulder"), Tools::ExcludeFootpathDisk(Id, BaseLocation, 150).Error.IsEmpty());
    TestTrue(TEXT("Busy"), Tools::ReplayFootpath(Id, {A, North, B}, 60, 15).Error.IsEmpty());
    TestTrue(TEXT("Quiet"), Tools::ReplayFootpath(Id, {A, South, B}, 60, 3).Error.IsEmpty());
    const auto Capture = Tools::CaptureFootpath(Id, A, B);
    if (!TestTrue(TEXT("Captured"), Capture.Error.IsEmpty() && !Capture.CaptureId.IsEmpty())) return false;
    TestTrue(TEXT("Above the boulder"), Capture.Points.ContainsByPredicate([&](FVector P) { return P.Y > BaseLocation.Y + 200; }));
    Tools::RegrowFootpaths(Id, 30000);
    TestTrue(TEXT("Live route recovered"), Tools::PreviewFootpath(Id, A, B).Points.IsEmpty());
    const auto Revised = Tools::RefineFootpath(Capture.CaptureId, A, North);
    if (!TestTrue(TEXT("Refine from snapshot"), Revised.Points.Num() >= 2 && Revised.CaptureId != Capture.CaptureId)) return false;
    TestTrue(TEXT("Stale review refused"), !Tools::KeepFootpath(Capture.CaptureId).Error.IsEmpty());
    const auto Kept = Tools::KeepFootpath(Revised.CaptureId);
    if (!TestTrue(TEXT("Kept exactly once"), !Kept.SplineActor.IsEmpty() && !Tools::KeepFootpath(Revised.CaptureId).Error.IsEmpty()))
        return false;
    const auto Lookup = [&]() -> USplineComponent*
    {
        for (TActorIterator<AActor> It(World); It; ++It)
            if (It->GetName() == Kept.SplineActor) return Cast<USplineComponent>(It->GetRootComponent());
        return nullptr;
    };
    auto* Line = Lookup();
    if (!TestNotNull(TEXT("Editable spline"), Line)) return false;
    TestEqual(TEXT("Point count"), Line->GetNumberOfSplinePoints(), Revised.Points.Num());
    for (int32 I = 0; I < Line->GetNumberOfSplinePoints() && I < Revised.Points.Num(); ++I)
    {
        TestTrue(TEXT("World knot"), Line->GetLocationAtSplinePoint(I, ESplineCoordinateSpace::World).Equals(Revised.Points[I], 0.001));
        TestTrue(TEXT("Linear"), Line->GetSplinePointType(I) == ESplinePointType::Linear);
    }
    TestTrue(TEXT("Undo removes actor"), GEditor->UndoTransaction() && !Lookup());
    TestTrue(TEXT("Redo restores spline"), GEditor->RedoTransaction() && Lookup() &&
        Lookup()->GetNumberOfSplinePoints() == Revised.Points.Num());
    TestTrue(TEXT("Leave the level clean"), GEditor->UndoTransaction() && !Lookup());
    return true;
}
#endif
