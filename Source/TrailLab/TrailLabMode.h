#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "OpenFootpathField.h"
#include "TrailLabMode.generated.h"

class UFootpathWalkerComponent;

UCLASS()
class ATrailLabMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ATrailLabMode();
    void Tick(float Seconds) override;
    void Draw(UCanvas& Canvas) const;

private:
    UPROPERTY() TObjectPtr<AOpenFootpathField> Field;
    UPROPERTY() TObjectPtr<UFootpathWalkerComponent> Walker;
    FFootpathSnapshot Saved;
    TArray<FVector> Route;
    FString CaptureDir;
    FString Message;
    int32 Frame = 0;
    int32 Sequence = 0;
    bool bOverlay = true;
    bool bShowRoute = false;

    void Build(APlayerController& Player);
    void BuildMeadow();
    void Walk(bool bNorth, int32 Count);
    void Reset();
    void React(APlayerController& Player);
    void Refresh();
    void Capture();
};

UCLASS()
class ATrailLabHUD : public AHUD
{
    GENERATED_BODY()
public:
    void DrawHUD() override;
};
