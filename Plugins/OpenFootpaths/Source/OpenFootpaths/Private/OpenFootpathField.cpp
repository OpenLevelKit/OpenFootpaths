#include "OpenFootpathField.h"
#include "FootpathGrid.h"

#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RHI.h"
#include "TimerManager.h"

bool FFootpathSettings::IsValid() const
{
    using G = Footpaths::Grid;
    return Resolution.X >= G::MinSize && Resolution.X <= G::MaxSize &&
        Resolution.Y >= G::MinSize && Resolution.Y <= G::MaxSize &&
        CellSizeCm >= 1 && CellSizeCm <= 10000 &&
        FullWearTrips >= 0.01f && FullWearTrips <= G::MaxTrips &&
        HalfLifeSeconds >= 0.01f && FMath::IsFinite(HalfLifeSeconds);
}

AOpenFootpathField::AOpenFootpathField()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Center")));
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

void AOpenFootpathField::BeginPlay()
{
    if (!Grid && !Configure(InitialSettings))
        UE_LOG(LogTemp, Warning, TEXT("OpenFootpaths could not initialize the field. Check the settings."));
    Super::BeginPlay();
    if (bAutomaticRegrowth)
        GetWorldTimerManager().SetTimer(RegrowthTimer, this, &AOpenFootpathField::AgeOneSecond, 1.f, true);
}

void AOpenFootpathField::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(RegrowthTimer);
    Super::EndPlay(Reason);
}

void AOpenFootpathField::AgeOneSecond()
{
    Regrow(1);
}

bool AOpenFootpathField::Configure(const FFootpathSettings& Settings)
{
    if (!Settings.IsValid() || GetActorLocation().ContainsNaN()) return false;
    if (!Grid) Grid = MakeShared<Footpaths::Grid>();
    Grid->Reset(Settings.Resolution.X, Settings.Resolution.Y);
    ActiveSettings = Settings;
    Center = GetActorLocation();
    RefreshBindings();
    return true;
}

Footpaths::Point AOpenFootpathField::Local(FVector Position) const
{
    const FVector P = (Position - Center) / ActiveSettings.CellSizeCm;
    return {P.X + Grid->Width() * 0.5, P.Y + Grid->Height() * 0.5, P.Z};
}

FVector AOpenFootpathField::WorldPoint(Footpaths::Point P) const
{
    return Center + FVector(P.X - Grid->Width() * 0.5, P.Y - Grid->Height() * 0.5, P.Z) * ActiveSettings.CellSizeCm;
}

bool AOpenFootpathField::ContainsGroundPoint(FVector Position) const
{
    return Grid && Grid->Contains(Local(Position));
}

bool AOpenFootpathField::RecordSegment(FVector From, FVector To, float RadiusCm, float Passes)
{
    if (!Grid || !Grid->Add(Local(From), Local(To), RadiusCm / ActiveSettings.CellSizeCm, Passes)) return false;
    ScheduleUpload();
    return true;
}

bool AOpenFootpathField::ExcludeDisk(FVector Position, float RadiusCm, bool bExclude)
{
    if (!Grid || !Grid->BlockDisk(Local(Position), RadiusCm / ActiveSettings.CellSizeCm, bExclude)) return false;
    ScheduleUpload();
    return true;
}

bool AOpenFootpathField::Regrow(double Seconds)
{
    if (!Grid || !Grid->Age(Seconds / ActiveSettings.HalfLifeSeconds)) return false;
    ScheduleUpload();
    return true;
}

bool AOpenFootpathField::SampleGround(FVector Position, FFootpathSample& Sample) const
{
    Sample = {};
    if (!ContainsGroundPoint(Position)) return false;
    const Footpaths::Point P = Local(Position);
    const Footpaths::Cell C = Grid->At(int(P.X), int(P.Y));
    Sample.Trips = FMath::Max(0.f, C.Trips);
    Sample.Wear = FMath::Min(1.f, Sample.Trips / ActiveSettings.FullWearTrips);
    Sample.bExcluded = C.IsBlocked();
    Sample.GroundZ = Center.Z + double(C.Height) * ActiveSettings.CellSizeCm;
    return true;
}

TArray<FVector> AOpenFootpathField::FindRoute(FVector From, FVector To, float MinimumTrips) const
{
    TArray<FVector> Line;
    if (Grid)
    {
        const auto Route = Grid->Route(Local(From), Local(To), MinimumTrips);
        Line.Reserve(int32(Route.size()));
        for (const auto& P : Route) Line.Add(WorldPoint(P));
    }
    return Line;
}

FFootpathSnapshot AOpenFootpathField::MakeSnapshot() const
{
    FFootpathSnapshot Result;
    if (!Grid) return Result;
    Result.Version = 1;
    Result.Settings = ActiveSettings;
    Result.Center = Center;
    const auto Rows = Grid->Snapshot();
    Result.Cells.Reserve(int32(Rows.size()));
    for (const auto& R : Rows)
    {
        FFootpathRecord& Dest = Result.Cells.AddDefaulted_GetRef();
        Dest.Index = R.Index;
        Dest.Trips = R.Value.Trips;
        Dest.Height = R.Value.Height;
    }
    return Result;
}

bool AOpenFootpathField::RestoreSnapshot(const FFootpathSnapshot& Snapshot)
{
    const FIntPoint Size = Snapshot.Settings.Resolution;
    if (Snapshot.Version != 1 || !Snapshot.Settings.IsValid() || Snapshot.Center.ContainsNaN() ||
        Snapshot.Cells.Num() > Size.X * Size.Y) return false;
    std::vector<Footpaths::Grid::Record> Records;
    Records.reserve(Snapshot.Cells.Num());
    for (const FFootpathRecord& R : Snapshot.Cells)
        Records.push_back({R.Index, {R.Trips, R.Height}});
    TSharedPtr<Footpaths::Grid> Target = Grid;
    if (!Target) Target = MakeShared<Footpaths::Grid>();
    if (!Target->Restore(Size.X, Size.Y, Records)) return false;
    Grid = MoveTemp(Target);
    ActiveSettings = Snapshot.Settings;
    Center = Snapshot.Center;
    RefreshBindings();
    return true;
}

void AOpenFootpathField::ScheduleUpload()
{
    if (Mask && !Grid->Dirty().Empty() && !IsActorTickEnabled()) SetActorTickEnabled(true);
}

void AOpenFootpathField::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    FlushMask();
}

UTexture2D* AOpenFootpathField::GetOrCreateMask()
{
    if (!Grid || !FApp::CanEverRender() || GetNetMode() == NM_DedicatedServer) return nullptr;
    if (!Mask)
    {
        Mask = UTexture2D::CreateTransient(Grid->Width(), Grid->Height(), PF_G8);
        if (!Mask) return nullptr;
        Mask->SRGB = false;
        Mask->Filter = TF_Bilinear;
        Mask->AddressX = TA_Clamp;
        Mask->AddressY = TA_Clamp;
        Mask->NeverStream = true;
        Mask->UpdateResource();
        Grid->Invalidate();
        FlushMask();
    }
    return Mask;
}

int32 AOpenFootpathField::FlushMask()
{
    SetActorTickEnabled(false);
    if (!Grid || !Mask || Grid->Dirty().Empty()) return 0;
    const Footpaths::Box B = Grid->Dirty();
    struct FUpload
    {
        TArray<uint8> Data;
        FUpdateTextureRegion2D Region;
    };
    // Both arrays must outlive the game thread call, including on shutdown.
    auto Upload = MakeShared<FUpload, ESPMode::ThreadSafe>();
    const int32 Bytes = B.Width() * B.Height();
    Upload->Data.SetNumUninitialized(Bytes);
    if (!Grid->RenderMask(Upload->Data.GetData(), Bytes, ActiveSettings.FullWearTrips)) return 0;
    Upload->Region = FUpdateTextureRegion2D(B.X0, B.Y0, 0, 0, B.Width(), B.Height());
    Mask->UpdateTextureRegions(0, 1, &Upload->Region, B.Width(), 1, Upload->Data.GetData(),
        [Upload](uint8*, const FUpdateTextureRegion2D*) {});
    return Bytes;
}

bool AOpenFootpathField::BindMaterial(UMaterialInstanceDynamic* Material)
{
    if (!IsValid(Material) || !GetOrCreateMask()) return false;
    Materials.AddUnique(Material);
    RefreshBindings();
    return true;
}

void AOpenFootpathField::RefreshBindings()
{
    if (!Mask) return;
    if (Grid->Width() != Mask->GetSizeX() || Grid->Height() != Mask->GetSizeY())
    {
        Mask = nullptr;
        if (!GetOrCreateMask()) return;
    }
    const FVector Min = WorldPoint({});
    const FLinearColor Bounds(float(Min.X), float(Min.Y),
        1.f / (Grid->Width() * ActiveSettings.CellSizeCm), 1.f / (Grid->Height() * ActiveSettings.CellSizeCm));
    Materials.RemoveAllSwap([](const auto& Entry) { return !Entry.IsValid(); });
    for (const auto& Entry : Materials)
    {
        Entry->SetTextureParameterValue(TEXT("FootpathMask"), Mask);
        Entry->SetVectorParameterValue(TEXT("FootpathBounds"), Bounds);
    }
    ScheduleUpload();
}
