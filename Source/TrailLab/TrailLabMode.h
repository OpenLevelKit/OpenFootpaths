#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "InputCoreTypes.h"
#include "OpenFootpathField.h"
#include "TrailLabMode.generated.h"

class UCameraComponent;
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
    UPROPERTY() TObjectPtr<UCameraComponent> View;
    UPROPERTY() TObjectPtr<UFootpathWalkerComponent> Walker;
    FFootpathSnapshot Saved;
    FFootpathSnapshot BeforeEdit;
    TArray<FVector> Route;
    FString CaptureDir;
    FString Message;
    int32 Frame = 0;
    int32 Sequence = 0;
    int32 Hover = INDEX_NONE;
    int32 Brush = 1;
    double AgeSeconds = 0;
    double RestSeconds = 0;
    bool bGrowing = false;
    bool bWorn = false;
    bool bStroke = false;
    bool bWaitForRelease = false;
    bool bCanUndo = false;
    bool bCanRestore = false;
    bool bOverlay = true;
    bool bShowRoute = false;

    void Build(APlayerController& Player);
    void BuildMeadow();
    void Walk(bool bNorth, int32 Count);
    void Reset();
    void React(APlayerController& Player, float Seconds, int32 Width, int32 Height);
    void Grow(float Seconds);
    void Edit(FKey Key);
    void Remember();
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
