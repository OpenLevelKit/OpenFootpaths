#include "TrailLabMode.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "FootpathWalkerComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

ATrailLabMode::ATrailLabMode()
{
    DefaultPawnClass = nullptr;
    HUDClass = ATrailLabHUD::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
}

void ATrailLabMode::Build(APlayerController& Player)
{
#if WITH_EDITOR
    FString Run;
    FGuid Id;
    if (!GIsEditor && FParse::Value(FCommandLine::Get(), TEXT("TrailCapture="), Run) &&
        FGuid::ParseExact(Run, EGuidFormats::Digits, Id))
        CaptureDir = FPaths::ProjectSavedDir() / TEXT("Screenshots/TrailLab") / Run;
#endif
    Player.bShowMouseCursor = CaptureDir.IsEmpty();
    Player.SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
        .SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    Field = GetWorld()->SpawnActorDeferred<AOpenFootpathField>(AOpenFootpathField::StaticClass(), FTransform::Identity);
    Field->bAutomaticRegrowth = false;
    // Cover the screen edges as well as the markers. Keep the 10 cm cell size.
    Field->InitialSettings.Resolution = FIntPoint(384, 320);
    Field->RouteStart = FVector(-1080, 0, 0);
    Field->RouteEnd = -Field->RouteStart;
    Field->RouteMinimumTrips = 0.7f;
    Field->FinishSpawning(FTransform::Identity);
    Walker = NewObject<UFootpathWalkerComponent>(Field);
    Walker->bFollowCharacter = false;
    Walker->Field = Field;
    // Pointer samples on a fast continuous drag can be metres apart.
    // Releasing the button, leaving the field or touching the toolbar breaks the stroke.
    Walker->MaxStepCm = 5000;
    Walker->RadiusCm = 88;
    Walker->Strength = 12;
    Walker->RegisterComponent();
    Reset();
    const TCHAR* Args = FCommandLine::Get();
    const bool bEmpty = FParse::Param(Args, TEXT("TrailMeadow"));
    const bool bRecover = FParse::Param(Args, TEXT("TrailRecovery"));
    bGrowing = bEmpty || bRecover;
    if (!bEmpty)
    {
        Walk(true, 20);
        if (!bRecover) Walk(false, 5);
        else RestSeconds = 3;
    }
    BuildMeadow();
    Message = bRecover ? TEXT("Watch the upper path fade or draw another") :
        TEXT("Drag through the grass to draw a path");
}

void ATrailLabMode::Reset()
{
    Sequence = 0;
    bWorn = false;
    Walker->BreakTrail();
    Field->Configure(Field->InitialSettings);
    Field->ExcludeDisk(FVector::ZeroVector, 202);
    Message = TEXT("Cleared the meadow");
    Refresh();
}

void ATrailLabMode::Walk(bool bNorth, int32 Count)
{
    TArray<FVector> Points;
    Points.Reserve(49);
    for (int32 I = 0; I < Count; ++I)
    {
        const double Lane = 55 * FMath::Sin(2.4 * Sequence++);
        Points.Reset();
        for (int32 J = 0; J <= 48; ++J)
        {
            const double T = J / 48.;
            const double Side = bNorth ? -1 : 1;
            const double Arc = FMath::Square(FMath::Sin(T * UE_PI));
            const double Y = Side * Arc * (372 + Lane + 51 * FMath::Sin(5 * T)) +
                79 * FMath::Sin(UE_TWO_PI * T) + 28 * FMath::Sin(3 * UE_TWO_PI * T);
            Points.Emplace(FMath::Lerp(-1080., 1080., T), Y, 0);
        }
        Field->RecordWalk(Points, 96);
    }
    bWorn = true;
    Message = bNorth ? TEXT("Added walks on the upper fork") : TEXT("Added walks on the lower fork");
    Refresh();
}

void ATrailLabMode::Refresh()
{
    if (bShowRoute) Route = Field->FindRoute(Field->RouteStart, Field->RouteEnd, Field->RouteMinimumTrips);
    else Route.Reset();
}

void ATrailLabMode::Tick(float Seconds)
{
    Super::Tick(Seconds);
    auto* Player = GetWorld()->GetFirstPlayerController();
    if (!Player || !Player->IsLocalPlayerController()) return;
    int32 Width, Height;
    Player->GetViewportSize(Width, Height);
    if (Width <= 0 || Height <= 0) return;
    ++Frame;
    if (!Field) Build(*Player);
    // Keep the whole 16:9 play area visible. A vertical FOV alone crops A and B in narrower windows.
    View->SetAspectRatioAxisConstraint(Width < Height * View->AspectRatio
        ? AspectRatio_MaintainXFOV : AspectRatio_MaintainYFOV);
    if (CaptureDir.IsEmpty()) React(*Player, Seconds, Width, Height);
    else Capture();
}

void ATrailLabMode::Capture()
{
#if WITH_EDITOR
    const auto Shot = [&](const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(CaptureDir / Name + TEXT(".png"), false, false);
    };
    switch (Frame)
    {
        case 60: Shot(TEXT("Controls")); break;
        case 61: bOverlay = false; Saved = Field->MakeSnapshot(); break;
        case 80: Shot(TEXT("Fork")); break;
        case 81: bShowRoute = true; Refresh(); break;
        case 95: Shot(TEXT("North")); break;
        case 96: bShowRoute = false; Field->Regrow(1800); Refresh(); break;
        case 119: Shot(TEXT("Regrown")); break;
        case 120: Walk(false, 30); bShowRoute = true; Refresh(); break;
        case 145: Shot(TEXT("South")); break;
        case 146: Field->RestoreSnapshot(Saved); bShowRoute = false; Refresh(); break;
        case 175: Shot(TEXT("Restored")); break;
        case 182: FPlatformMisc::RequestExit(false); break;
        default: break;
    }
#endif
}
