#pragma once

#include "EditorSubsystem.h"
#include "OpenFootpathField.h"
#include "ToolsetCore/ToolsetProvider.h"
#include "OpenFootpathsToolset.generated.h"

USTRUCT(BlueprintType)
struct FFootpathReport
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") FString Error;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") FString Id;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") bool bPlaying = false;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") FVector Center = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") FFootpathSettings Settings;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") FVector Start = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") FVector End = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") float MinimumTrips = 0;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") FFootpathSample Sample;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") TArray<FVector> Points;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") FString CaptureId;
    UPROPERTY(BlueprintReadOnly, Category="OpenFootpaths") FString SplineActor;
};

/** Rehearse walks, inspect ground wear and keep a reviewed route. World coordinates are centimetres. */
UCLASS()
class UOpenFootpathsToolset : public UEditorSubsystem, public IToolsetProvider
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    static UWorld* ActiveWorld();

    /** List fields in the active play world or editor. Use Id and the suggested Start and End for previews. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Read"), Category="OpenFootpaths")
    static TArray<FFootpathReport> ListFootpaths();

    /** Create an undoable field in the current editable level outside play. Width and height are 8 to 1024 cells. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Write"), Category="OpenFootpaths")
    static FFootpathReport CreateFootpathField(FVector Center, int32 Width = 256, int32 Height = 256, float CellSizeCm = 10);

    /** Read trips, normalized wear, exclusion and ground Z at one position. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Read"), Category="OpenFootpaths")
    static FFootpathReport SampleFootpath(const FString& Id, FVector Position);

    /** Apply 2 to 256 connected ground points to the transient wear field. Radius 1 to 64 cells, passes up to 1024. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Write"), Category="OpenFootpaths")
    static FFootpathReport ReplayFootpath(const FString& Id, const TArray<FVector>& GroundPoints, float RadiusCm = 45, float Passes = 1);

    /** Clear and exclude cell centers in a disk, or release them. This changes session state only. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Write"), Category="OpenFootpaths")
    static FFootpathReport ExcludeFootpathDisk(const FString& Id, FVector Position, float RadiusCm, bool bExclude = true);

    /** Age a field by nonnegative game seconds. Exclusions and kept splines stay in place. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Write"), Category="OpenFootpaths")
    static FFootpathReport RegrowFootpaths(const FString& Id, double Seconds);

    /** Read a connected route between two worn points without retaining or editing anything. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Read"), Category="OpenFootpaths")
    static FFootpathReport PreviewFootpath(const FString& Id, FVector Start, FVector End, float MinimumTrips = 1);

    /** Replace the previous review with a session-only snapshot and route. Call during play to carry it back to the editor. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Write"), Category="OpenFootpaths")
    static FFootpathReport CaptureFootpath(const FString& Id, FVector Start, FVector End, float MinimumTrips = 1);

    /** Inspect the last capture after play. Requires the same editor level. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Read"), Category="OpenFootpaths")
    static FFootpathReport GetFootpathCapture();

    /** Choose new endpoints on the captured grid without rerunning play. Issues a new review ID on success. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Write"), Category="OpenFootpaths")
    static FFootpathReport RefineFootpath(const FString& CaptureId, FVector Start, FVector End, float MinimumTrips = 1);

    /** After explicit review and user approval, turn that capture into one undoable spline actor outside play. Does not save. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Write"), Category="OpenFootpaths")
    static FFootpathReport KeepFootpath(const FString& CaptureId);

    /** Release a reviewed snapshot without creating a spline. */
    UFUNCTION(BlueprintCallable, meta=(AICallable, AIAccessMode="Write"), Category="OpenFootpaths")
    static FFootpathReport DiscardFootpath(const FString& CaptureId);

private:
    TWeakObjectPtr<ULevel> SourceLevel;
    FFootpathSnapshot Snapshot;
    FFootpathReport Review;
    void ClearReview();
    void RegisterMenus();
    void CaptureSuggested();
    void DrawPreview();
    void KeepReviewed();
    void DiscardReviewed();
};
