#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OpenFootpathField.generated.h"

class ALandscapeProxy;
class UMaterialInstanceDynamic;
class UTexture2D;
namespace Footpaths { class Grid; struct Point; }

USTRUCT(BlueprintType)
struct OPENFOOTPATHS_API FFootpathSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Footpaths")
    FIntPoint Resolution = FIntPoint(256, 256);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Footpaths", meta=(ClampMin="1", Units="cm"))
    float CellSizeCm = 10;

    /** Passing through a cell center this many times produces a white mask. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Footpaths", meta=(ClampMin="0.01"))
    float FullWearTrips = 16;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Footpaths", meta=(ClampMin="0.01", Units="s"))
    float HalfLifeSeconds = 300;

    bool IsValid() const;
    Footpaths::Point ToCell(FVector Center, FVector Position) const;
    FVector ToWorld(FVector Center, Footpaths::Point P) const;
};

USTRUCT(BlueprintType)
struct OPENFOOTPATHS_API FFootpathSample
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Footpaths") float Trips = 0;
    UPROPERTY(BlueprintReadOnly, Category="Footpaths") float Wear = 0;
    UPROPERTY(BlueprintReadOnly, Category="Footpaths") bool bExcluded = false;
    UPROPERTY(BlueprintReadOnly, Category="Footpaths") double GroundZ = 0;
};

USTRUCT()
struct FFootpathRecord
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int32 Index = 0;
    UPROPERTY(SaveGame) float Trips = 0;
    UPROPERTY(SaveGame) float Height = 0;
};

/** Sparse aggregate data only. Store this struct on a SaveGame object. */
USTRUCT(BlueprintType)
struct OPENFOOTPATHS_API FFootpathSnapshot
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int32 Version = 0;
    UPROPERTY(SaveGame) FFootpathSettings Settings;
    UPROPERTY(SaveGame) FVector Center = FVector::ZeroVector;
    UPROPERTY(SaveGame) TArray<FFootpathRecord> Cells;

    bool RestoreGrid(Footpaths::Grid& Target) const;
    TArray<FVector> FindRoute(FVector From, FVector To, float MinimumTrips) const;
};

/**
 * Local, single-surface XY field. Centered on the actor at initialization.
 * Rotation, scale and subsequent actor movement do not move recorded trails.
 */
UCLASS(BlueprintType, Blueprintable, ClassGroup=OpenFootpaths)
class OPENFOOTPATHS_API AOpenFootpathField : public AActor
{
    GENERATED_BODY()
public:
    AOpenFootpathField();

    /** Used at BeginPlay unless Configure or RestoreSnapshot was called first. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Footpaths")
    FFootpathSettings InitialSettings;

    /** Regrow once per second of game time. Disable for explicit simulation steps. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Footpaths")
    bool bAutomaticRegrowth = true;

    /** Suggested endpoints for the editor's capture command, in world axes relative to the field center. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footpaths|Route", meta=(MakeEditWidget=true))
    FVector RouteStart = FVector(-800, 0, 0);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footpaths|Route", meta=(MakeEditWidget=true))
    FVector RouteEnd = FVector(800, 0, 0);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footpaths|Route", meta=(ClampMin="0.01"))
    float RouteMinimumTrips = 1;

    /** Clear the field and its exclusions. Invalid settings leave it intact. */
    UFUNCTION(BlueprintCallable, Category="Footpaths")
    bool Configure(const FFootpathSettings& Settings);

    UFUNCTION(BlueprintPure, Category="Footpaths")
    bool IsConfigured() const { return Grid.IsValid(); }

    UFUNCTION(BlueprintPure, Category="Footpaths")
    FFootpathSettings GetSettings() const { return ActiveSettings; }

    UFUNCTION(BlueprintPure, Category="Footpaths")
    FVector GetFieldCenter() const { return Center; }

    UFUNCTION(BlueprintPure, Category="Footpaths")
    bool ContainsGroundPoint(FVector Position) const;

    /** Submit a continuous ground segment. Radius must span 1 to 64 cells. */
    UFUNCTION(BlueprintCallable, Category="Footpaths")
    bool RecordSegment(FVector From, FVector To, float RadiusCm = 45, float Passes = 1);

    /** Replay 2 to 256 connected ground points. Validate the entire walk before painting. */
    UFUNCTION(BlueprintCallable, Category="Footpaths")
    bool RecordWalk(const TArray<FVector>& GroundPoints, float RadiusCm = 45, float Passes = 1);

    /** Affect cells whose centers fall inside the disk. Unblocking leaves bare, unused cells. */
    UFUNCTION(BlueprintCallable, Category="Footpaths")
    bool ExcludeDisk(FVector Position, float RadiusCm, bool bExclude = true);

    UFUNCTION(BlueprintCallable, Category="Footpaths")
    bool Regrow(double Seconds);

    /** False outside the field. Ground Z is meaningful only where Trips is positive. */
    UFUNCTION(BlueprintPure, Category="Footpaths")
    bool SampleGround(FVector Position, FFootpathSample& Sample) const;

    /** Select a connected, traffic-weighted corridor. Empty if either endpoint lacks support. */
    UFUNCTION(BlueprintCallable, Category="Footpaths")
    TArray<FVector> FindRoute(FVector From, FVector To, float MinimumTrips = 1) const;

    UFUNCTION(BlueprintCallable, Category="Footpaths")
    FFootpathSnapshot MakeSnapshot() const;

    /** Atomically restores the saved dimensions, world anchor, settings and cells. */
    UFUNCTION(BlueprintCallable, Category="Footpaths")
    bool RestoreSnapshot(const FFootpathSnapshot& Snapshot);

    /** Bind FootpathMask and FootpathBounds and keep them current across restores. */
    UFUNCTION(BlueprintCallable, Category="Footpaths|Rendering")
    bool BindMaterial(UMaterialInstanceDynamic* Material);

    /** Enable Use Dynamic Material Instance on this Landscape or streaming proxy before play. */
    UFUNCTION(BlueprintCallable, Category="Footpaths|Rendering")
    bool BindLandscape(ALandscapeProxy* Landscape);

    /** Create the mask on demand. The field automatically batches subsequent uploads. */
    UFUNCTION(BlueprintCallable, Category="Footpaths|Rendering")
    UTexture2D* GetOrCreateMask();

    /** Queue a pending update immediately. Returns the number of source bytes submitted. */
    UFUNCTION(BlueprintCallable, Category="Footpaths|Rendering")
    int32 FlushMask();

    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    TSharedPtr<Footpaths::Grid> Grid;
    FVector Center = FVector::ZeroVector;
    FFootpathSettings ActiveSettings;
    FTimerHandle RegrowthTimer;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> Mask;
    TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Materials;
    TArray<TWeakObjectPtr<ALandscapeProxy>> Landscapes;

    FLinearColor MaterialBounds() const;
    void Apply(UMaterialInstanceDynamic* Material) const;
    void Apply(ALandscapeProxy* Landscape) const;
    void RefreshBindings();
    void ScheduleUpload();
    void AgeOneSecond();
};
