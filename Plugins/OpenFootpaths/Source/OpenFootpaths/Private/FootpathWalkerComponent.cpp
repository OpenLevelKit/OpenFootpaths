#include "FootpathWalkerComponent.h"
#include "OpenFootpathField.h"

#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UFootpathWalkerComponent::UFootpathWalkerComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UFootpathWalkerComponent::BeginPlay()
{
    Super::BeginPlay();
    SetComponentTickEnabled(bFollowCharacter && IsValid(Cast<ACharacter>(GetOwner())));
}

void UFootpathWalkerComponent::BreakTrail()
{
    PreviousField.Reset();
}

bool UFootpathWalkerComponent::SubmitContact(FVector GroundPoint, bool bGrounded)
{
    if (!bGrounded || !IsValid(Field) || !Field->ContainsGroundPoint(GroundPoint))
    {
        BreakTrail();
        return false;
    }
    const bool bConnected = PreviousField.Get() == Field && MaxStepCm > 0 && FMath::IsFinite(MaxStepCm) &&
        FVector::DistSquared(Previous, GroundPoint) <= FMath::Square(double(MaxStepCm));
    const FVector From = Previous;
    PreviousField = Field;
    Previous = GroundPoint;
    return bConnected && !From.Equals(GroundPoint) && Field->RecordSegment(From, GroundPoint, RadiusCm, Strength);
}

void UFootpathWalkerComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    if (!bFollowCharacter || !Character || !Character->GetCharacterMovement() ||
        !Character->GetCharacterMovement()->IsMovingOnGround() || !Character->GetCapsuleComponent())
    {
        BreakTrail();
        return;
    }
    const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
    SubmitContact(Capsule->GetComponentLocation() - Capsule->GetUpVector() * Capsule->GetScaledCapsuleHalfHeight());
}
