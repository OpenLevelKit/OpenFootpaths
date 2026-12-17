#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FootpathWalkerComponent.generated.h"

class AOpenFootpathField;

/** Attach to a walking character, or submit ground contacts explicitly on any pawn. */
UCLASS(ClassGroup=OpenFootpaths, meta=(BlueprintSpawnableComponent))
class OPENFOOTPATHS_API UFootpathWalkerComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFootpathWalkerComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footpaths")
    TObjectPtr<AOpenFootpathField> Field;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footpaths", meta=(Units="cm", ClampMin="1"))
    float RadiusCm = 45;

    /** Break continuity instead of drawing a long line through a teleport. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footpaths", meta=(Units="cm", ClampMin="1"))
    float MaxStepCm = 200;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footpaths", meta=(ClampMin="0.01", ClampMax="1024"))
    float Strength = 1;

    /** Sample the bottom of a character capsule after movement. Disable for manual contacts. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Footpaths")
    bool bFollowCharacter = true;

    /** No wear occurs until two continuous, grounded samples have been received. */
    UFUNCTION(BlueprintCallable, Category="Footpaths")
    bool SubmitContact(FVector GroundPoint, bool bGrounded = true);

    UFUNCTION(BlueprintCallable, Category="Footpaths")
    void BreakTrail();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

protected:
    virtual void BeginPlay() override;

private:
    TWeakObjectPtr<AOpenFootpathField> PreviousField;
    FVector Previous = FVector::ZeroVector;
};
