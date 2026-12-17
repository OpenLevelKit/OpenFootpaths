#include "OpenFootpathsToolset.h"

#include "Components/SplineComponent.h"
#include "Editor.h"
#include "Engine/Level.h"
#include "EngineUtils.h"
#include "LevelUtils.h"
#include "ScopedTransaction.h"
#include "ToolMenus.h"
#include "ToolsetRegistry/UToolsetRegistry.h"

using FReport = FFootpathReport;

void UOpenFootpathsToolset::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UToolsetRegistry::RegisterToolsetClass(StaticClass());
    UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateUObject(
        this, &UOpenFootpathsToolset::RegisterMenus));
}

void UOpenFootpathsToolset::Deinitialize()
{
    UToolMenus::UnRegisterStartupCallback(this);
    UToolMenus::UnregisterOwner(this);
    UToolsetRegistry::UnregisterToolsetClass(StaticClass());
    Super::Deinitialize();
}

UWorld* UOpenFootpathsToolset::ActiveWorld()
{
    if (!GEditor) return nullptr;
    return GEditor->PlayWorld ? GEditor->PlayWorld.Get() : GEditor->GetEditorWorldContext().World();
}

namespace
{
FReport Fail(const TCHAR* Why)
{
    FReport Result;
    Result.Error = Why;
    return Result;
}

UOpenFootpathsToolset* Session()
{
    return GEditor ? GEditor->GetEditorSubsystem<UOpenFootpathsToolset>() : nullptr;
}

ULevel* CurrentLevel()
{
    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    return World ? World->GetCurrentLevel() : nullptr;
}

bool Editable(ULevel* Level)
{
    return Level && !GEditor->PlayWorld && !FLevelUtils::IsLevelLocked(Level) && Level->bIsVisible;
}

AOpenFootpathField* FieldById(const FString& Id, bool bInitialize = false)
{
    AOpenFootpathField* Found = nullptr;
    if (UWorld* World = UOpenFootpathsToolset::ActiveWorld())
    {
        for (TActorIterator<AOpenFootpathField> It(World); It; ++It)
        {
            if (It->GetName() != Id) continue;
            if (Found) return nullptr;
            Found = *It;
        }
    }
    if (bInitialize && Found && !Found->IsConfigured() && !Found->Configure(Found->InitialSettings)) return nullptr;
    return Found;
}

FReport Describe(AOpenFootpathField* Field)
{
    if (!Field) return Fail(TEXT("Unknown or ambiguous field. Call ListFootpaths."));
    FReport R;
    R.Id = Field->GetName();
    R.bPlaying = GEditor && GEditor->PlayWorld;
    R.Center = Field->IsConfigured() ? Field->GetFieldCenter() : Field->GetActorLocation();
    R.Settings = Field->IsConfigured() ? Field->GetSettings() : Field->InitialSettings;
    R.Start = R.Center + Field->RouteStart;
    R.End = R.Center + Field->RouteEnd;
    R.MinimumTrips = Field->RouteMinimumTrips;
    return R;
}

FReport Path(FReport R, FVector Start, FVector End, float MinimumTrips, TArray<FVector> Points)
{
    if (Points.Num() < 2) return Fail(TEXT("No continuous worn corridor. Check endpoints, exclusions and minimum trips."));
    if (Points.Num() > 4096) return Fail(TEXT("Select a shorter section for review."));
    R.Start = Start;
    R.End = End;
    R.MinimumTrips = MinimumTrips;
    R.Points = MoveTemp(Points);
    return R;
}

template<class T>
T* Place(ULevel* Level, FVector Location)
{
    Level->Modify();
    FActorSpawnParameters Spawn;
    Spawn.OverrideLevel = Level;
    Spawn.ObjectFlags = RF_Transactional;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return Level->GetWorld()->SpawnActor<T>(Location, FRotator::ZeroRotator, Spawn);
}

const TCHAR* Stale = TEXT("Review ID is missing, stale or from another level. Check GetFootpathCapture.");
}

TArray<FReport> UOpenFootpathsToolset::ListFootpaths()
{
    TArray<FReport> All;
    if (UWorld* World = ActiveWorld())
        for (TActorIterator<AOpenFootpathField> It(World); It; ++It)
            All.Add(Describe(*It));
    return All;
}

FReport UOpenFootpathsToolset::CreateFootpathField(FVector Center, int32 Width, int32 Height, float CellSizeCm)
{
    ULevel* Level = CurrentLevel();
    if (!Editable(Level)) return Fail(TEXT("Stop play and choose a visible, unlocked editor level."));
    FFootpathSettings Settings;
    Settings.Resolution = {Width, Height};
    Settings.CellSizeCm = CellSizeCm;
    if (!Settings.IsValid() || Center.ContainsNaN() || Center.GetAbsMax() > HALF_WORLD_MAX)
        return Fail(TEXT("Check the world center, 8 to 1024 cells per side and 1 to 10000 cm per cell."));
    const FScopedTransaction Transaction(NSLOCTEXT("OpenFootpaths", "Field", "Add footpath field"));
    AOpenFootpathField* Field = Place<AOpenFootpathField>(Level, Center);
    if (!Field) return Fail(TEXT("Could not create field."));
    Field->Modify();
    Field->InitialSettings = Settings;
    Field->RouteEnd.X = Width * CellSizeCm * 0.32;
    Field->RouteStart.X = -Field->RouteEnd.X;
    Field->Configure(Settings);
    return Describe(Field);
}

FReport UOpenFootpathsToolset::SampleFootpath(const FString& Id, FVector Position)
{
    auto* Field = FieldById(Id);
    if (!Field) return Describe(nullptr);
    FReport R = Describe(Field);
    if (!Field->SampleGround(Position, R.Sample)) R.Error = TEXT("Outside the field or the field is not initialized.");
    return R;
}

FReport UOpenFootpathsToolset::ReplayFootpath(const FString& Id, const TArray<FVector>& GroundPoints, float RadiusCm, float Passes)
{
    auto* Field = FieldById(Id, true);
    if (!Field) return Describe(nullptr);
    if (!Field->RecordWalk(GroundPoints, RadiusCm, Passes))
        return Fail(TEXT("Check walk length, bounds, radius and passes."));
    return Describe(Field);
}

FReport UOpenFootpathsToolset::ExcludeFootpathDisk(const FString& Id, FVector Position, float RadiusCm, bool bExclude)
{
    auto* Field = FieldById(Id, true);
    if (!Field) return Describe(nullptr);
    if (!Field->ExcludeDisk(Position, RadiusCm, bExclude)) return Fail(TEXT("Invalid disk center or radius."));
    return Describe(Field);
}

FReport UOpenFootpathsToolset::RegrowFootpaths(const FString& Id, double Seconds)
{
    auto* Field = FieldById(Id, true);
    if (!Field) return Describe(nullptr);
    if (!Field->Regrow(Seconds)) return Fail(TEXT("Provide a finite, nonnegative time."));
    return Describe(Field);
}

FReport UOpenFootpathsToolset::PreviewFootpath(const FString& Id, FVector Start, FVector End, float MinimumTrips)
{
    auto* Field = FieldById(Id);
    if (!Field) return Describe(nullptr);
    return Path(Describe(Field), Start, End, MinimumTrips, Field->FindRoute(Start, End, MinimumTrips));
}

FReport UOpenFootpathsToolset::CaptureFootpath(const FString& Id, FVector Start, FVector End, float MinimumTrips)
{
    auto* This = Session();
    auto* Field = FieldById(Id);
    ULevel* Level = CurrentLevel();
    if (!This || !Level || !Field) return Fail(TEXT("Open the editor level and choose a listed field."));
    FReport R = PreviewFootpath(Id, Start, End, MinimumTrips);
    if (!R.Error.IsEmpty()) return R;
    This->Snapshot = Field->MakeSnapshot();
    This->SourceLevel = Level;
    R.CaptureId = FGuid::NewGuid().ToString();
    This->Review = R;
    return R;
}

FReport UOpenFootpathsToolset::GetFootpathCapture()
{
    auto* This = Session();
    if (!This || !This->SourceLevel.IsValid() || This->SourceLevel.Get() != CurrentLevel()) return Fail(Stale);
    return This->Review;
}

FReport UOpenFootpathsToolset::RefineFootpath(const FString& CaptureId, FVector Start, FVector End, float MinimumTrips)
{
    if (CaptureId.IsEmpty() || GetFootpathCapture().CaptureId != CaptureId) return Fail(Stale);
    auto* This = Session();
    FReport R = Path(This->Review, Start, End, MinimumTrips, This->Snapshot.FindRoute(Start, End, MinimumTrips));
    if (!R.Error.IsEmpty()) return R;
    R.CaptureId = FGuid::NewGuid().ToString();
    This->Review = R;
    return R;
}

void UOpenFootpathsToolset::ClearReview()
{
    Review = {};
    Snapshot = {};
    SourceLevel.Reset();
}

FReport UOpenFootpathsToolset::DiscardFootpath(const FString& CaptureId)
{
    if (CaptureId.IsEmpty() || GetFootpathCapture().CaptureId != CaptureId) return Fail(Stale);
    Session()->ClearReview();
    return {};
}

FReport UOpenFootpathsToolset::KeepFootpath(const FString& CaptureId)
{
    FReport R = GetFootpathCapture();
    if (CaptureId.IsEmpty() || R.CaptureId != CaptureId) return Fail(Stale);
    ULevel* Level = CurrentLevel();
    if (!Editable(Level)) return Fail(TEXT("Stop play and return to the same visible, unlocked level."));

    const FScopedTransaction Transaction(NSLOCTEXT("OpenFootpaths", "Keep", "Keep walked path as spline"));
    const FVector First = R.Points[0];
    AActor* Owner = Place<AActor>(Level, First);
    if (!Owner) return Fail(TEXT("Could not create the spline actor."));
    Owner->Modify();
    Owner->SetActorLabel(TEXT("Walked Path"));
    Owner->Tags.Add(TEXT("OpenFootpaths"));
    auto* Spline = NewObject<USplineComponent>(Owner, TEXT("WalkedPath"), RF_Transactional);
    Owner->AddInstanceComponent(Spline);
    Owner->SetRootComponent(Spline);
    Spline->SetWorldLocation(First);
    Spline->ClearSplinePoints(false);
    // A smooth interpolant can cut across a blocked corner even if the knots are valid.
    for (int32 I = 0; I < R.Points.Num(); ++I)
    {
        Spline->AddSplinePoint(R.Points[I] - First, ESplineCoordinateSpace::Local, false);
        Spline->SetSplinePointType(I, ESplinePointType::Linear, false);
    }
    Spline->UpdateSpline();
    Spline->RegisterComponent();
    Owner->MarkPackageDirty();
    R.SplineActor = Owner->GetName();
    R.CaptureId.Reset();
    Session()->ClearReview();
    GEditor->RedrawLevelEditingViewports();
    return R;
}
