#include "OpenFootpathField.h"
#include "FootpathGrid.h"

#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "LandscapeProxy.h"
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

Footpaths::Point FFootpathSettings::ToCell(FVector Center, FVector Position) const
{
    const FVector P = (Position - Center) / CellSizeCm;
    return {P.X + Resolution.X * 0.5, P.Y + Resolution.Y * 0.5, P.Z};
}

FVector FFootpathSettings::ToWorld(FVector Center, Footpaths::Point P) const
{
    return Center + FVector(P.X - Resolution.X * 0.5, P.Y - Resolution.Y * 0.5, P.Z) * CellSizeCm;
}

bool AOpenFootpathField::ContainsGroundPoint(FVector Position) const
{
    return Grid && Grid->Contains(ActiveSettings.ToCell(Center, Position));
}

bool AOpenFootpathField::RecordSegment(FVector From, FVector To, float RadiusCm, float Passes)
{
    if (!Grid || !Grid->Add(ActiveSettings.ToCell(Center, From), ActiveSettings.ToCell(Center, To),
        RadiusCm / ActiveSettings.CellSizeCm, Passes)) return false;
    ScheduleUpload();
    return true;
}

bool AOpenFootpathField::RecordWalk(const TArray<FVector>& GroundPoints, float RadiusCm, float Passes)
{
    if (!Grid || GroundPoints.Num() < 2 || GroundPoints.Num() > 256) return false;
    for (const FVector& Point : GroundPoints)
        if (!ContainsGroundPoint(Point)) return false;
    for (int32 I = 1; I < GroundPoints.Num(); ++I)
        if (!RecordSegment(GroundPoints[I - 1], GroundPoints[I], RadiusCm, Passes)) return false;
    return true;
}

bool AOpenFootpathField::ExcludeDisk(FVector Position, float RadiusCm, bool bExclude)
{
    if (!Grid || !Grid->BlockDisk(ActiveSettings.ToCell(Center, Position),
        RadiusCm / ActiveSettings.CellSizeCm, bExclude)) return false;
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
    const Footpaths::Point P = ActiveSettings.ToCell(Center, Position);
    const Footpaths::Cell C = Grid->At(int(P.X), int(P.Y));
    Sample.Trips = FMath::Max(0.f, C.Trips);
    Sample.Wear = FMath::Min(1.f, Sample.Trips / ActiveSettings.FullWearTrips);
    Sample.bExcluded = C.IsBlocked();
    Sample.GroundZ = Center.Z + double(C.Height) * ActiveSettings.CellSizeCm;
    return true;
}

namespace
{
TArray<FVector> WorldRoute(const Footpaths::Grid& Grid, const FFootpathSettings& Settings,
    FVector Center, FVector From, FVector To, float MinimumTrips)
{
    TArray<FVector> Line;
    const auto Route = Grid.Route(Settings.ToCell(Center, From), Settings.ToCell(Center, To), MinimumTrips);
    Line.Reserve(int32(Route.size()));
    for (const auto& P : Route) Line.Add(Settings.ToWorld(Center, P));
    return Line;
}
}

TArray<FVector> AOpenFootpathField::FindRoute(FVector From, FVector To, float MinimumTrips) const
{
    return Grid ? WorldRoute(*Grid, ActiveSettings, Center, From, To, MinimumTrips) : TArray<FVector>{};
}

TArray<FVector> FFootpathSnapshot::FindRoute(FVector From, FVector To, float MinimumTrips) const
{
    Footpaths::Grid Temp;
    return RestoreGrid(Temp) ? WorldRoute(Temp, Settings, Center, From, To, MinimumTrips) : TArray<FVector>{};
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

bool FFootpathSnapshot::RestoreGrid(Footpaths::Grid& Target) const
{
    const FIntPoint Size = Settings.Resolution;
    if (Version != 1 || !Settings.IsValid() || Center.ContainsNaN() || Cells.Num() > Size.X * Size.Y) return false;
    std::vector<Footpaths::Grid::Record> Records;
    Records.reserve(Cells.Num());
    for (const FFootpathRecord& R : Cells)
        Records.push_back({R.Index, {R.Trips, R.Height}});
    return Target.Restore(Size.X, Size.Y, Records);
}

bool AOpenFootpathField::RestoreSnapshot(const FFootpathSnapshot& Snapshot)
{
    TSharedPtr<Footpaths::Grid> Target = Grid;
    if (!Target) Target = MakeShared<Footpaths::Grid>();
    if (!Snapshot.RestoreGrid(*Target)) return false;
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
    Apply(Material);
    return true;
}

bool AOpenFootpathField::BindLandscape(ALandscapeProxy* Landscape)
{
    if (!IsValid(Landscape) || !Landscape->bUseDynamicMaterialInstance || !GetOrCreateMask()) return false;
    Landscapes.AddUnique(Landscape);
    Apply(Landscape);
    return true;
}

FLinearColor AOpenFootpathField::MaterialBounds() const
{
    const FVector Min = ActiveSettings.ToWorld(Center, {});
    return FLinearColor(float(Min.X), float(Min.Y),
        1.f / (Grid->Width() * ActiveSettings.CellSizeCm), 1.f / (Grid->Height() * ActiveSettings.CellSizeCm));
}

void AOpenFootpathField::Apply(UMaterialInstanceDynamic* Material) const
{
    Material->SetTextureParameterValue(TEXT("FootpathMask"), Mask);
    Material->SetVectorParameterValue(TEXT("FootpathBounds"), MaterialBounds());
}

void AOpenFootpathField::Apply(ALandscapeProxy* Landscape) const
{
    Landscape->SetLandscapeMaterialTextureParameterValue(TEXT("FootpathMask"), Mask);
    Landscape->SetLandscapeMaterialVectorParameterValue(TEXT("FootpathBounds"), MaterialBounds());
}

void AOpenFootpathField::RefreshBindings()
{
    if (!Mask) return;
    if (Grid->Width() != Mask->GetSizeX() || Grid->Height() != Mask->GetSizeY())
    {
        Mask = nullptr;
        if (!GetOrCreateMask()) return;
    }
    const auto Expired = [](const auto& Entry) { return !Entry.IsValid(); };
    Materials.RemoveAllSwap(Expired);
    Landscapes.RemoveAllSwap(Expired);
    for (const auto& Entry : Materials) Apply(Entry.Get());
    for (const auto& Entry : Landscapes) Apply(Entry.Get());
    ScheduleUpload();
}
