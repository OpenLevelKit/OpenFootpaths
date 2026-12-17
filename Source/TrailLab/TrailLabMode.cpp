#include "TrailLabMode.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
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
    Field->RouteStart = FVector(-1080, 0, 0);
    Field->RouteEnd = -Field->RouteStart;
    Field->RouteMinimumTrips = 0.7f;
    Field->FinishSpawning(FTransform::Identity);
    Walker = NewObject<UFootpathWalkerComponent>(Field);
    Walker->bFollowCharacter = false;
    Walker->Field = Field;
    Walker->RadiusCm = 88;
    Walker->Strength = 6;
    Walker->RegisterComponent();
    Reset();
    Walk(true, 20);
    Walk(false, 5);
    BuildMeadow();
    Message = TEXT("Drag across the meadow to leave a track");
}

void ATrailLabMode::Reset()
{
    Sequence = 0;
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
    Message = bNorth ? TEXT("Added walks on the upper fork") : TEXT("Added walks on the lower fork");
    Refresh();
}

void ATrailLabMode::Refresh()
{
    if (bShowRoute) Route = Field->FindRoute(Field->RouteStart, Field->RouteEnd, Field->RouteMinimumTrips);
    else Route.Reset();
}

void ATrailLabMode::React(APlayerController& Player)
{
    const auto Press = [&](FKey Key) { return Player.WasInputKeyJustPressed(Key); };
    if (Press(EKeys::One)) Walk(true, 5);
    if (Press(EKeys::Two)) Walk(false, 5);
    if (Press(EKeys::C)) Reset();
    if (Press(EKeys::H)) bOverlay = !bOverlay;
    if (Press(EKeys::SpaceBar))
    {
        bShowRoute = !bShowRoute;
        Message = bShowRoute ? TEXT("Tools menu > Capture walked path during Play") : TEXT("Route hidden");
        Refresh();
    }
    if (Press(EKeys::G))
    {
        Field->Regrow(Field->GetSettings().HalfLifeSeconds);
        Message = TEXT("One half-life passed");
        Refresh();
    }
    if (Press(EKeys::S))
    {
        Saved = Field->MakeSnapshot();
        Message = TEXT("Saved a snapshot in memory");
    }
    if (Press(EKeys::L))
    {
        Message = Field->RestoreSnapshot(Saved) ? TEXT("Restored the snapshot") : TEXT("Press S to take a snapshot first");
        Walker->BreakTrail();
        Refresh();
    }

    FVector Eye, Direction;
    if (Player.IsInputKeyDown(EKeys::LeftMouseButton) &&
        Player.DeprojectMousePositionToWorld(Eye, Direction) && Direction.Z < -0.001)
    {
        if (Walker->SubmitContact(Eye - Direction * (Eye.Z / Direction.Z)))
        {
            bShowRoute = false;
            Message = TEXT("Space selects a route between the two markers");
            Refresh();
        }
    }
    else Walker->BreakTrail();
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
    if (CaptureDir.IsEmpty()) React(*Player);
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

void ATrailLabHUD::DrawHUD()
{
    Super::DrawHUD();
    if (Canvas)
        if (auto* Mode = GetWorld()->GetAuthGameMode<ATrailLabMode>())
            Mode->Draw(*Canvas);
}

void ATrailLabMode::Draw(UCanvas& Canvas) const
{
    if (!Field || Canvas.SizeX < 1) return;
    const double S = Canvas.SizeX / 1600.;
    const FLinearColor Navy = FColor(13, 35, 36);
    const FLinearColor Mint = FColor(133, 242, 203);
    const FLinearColor White = FColor(253, 250, 236);
    auto Box = [&](double X, double Y, double W, double H, FLinearColor C)
    {
        FCanvasTileItem Tile({X*S, Y*S}, {W*S, H*S}, C);
        Tile.BlendMode = SE_BLEND_Translucent;
        Canvas.DrawItem(Tile);
    };
    auto Text = [&](const FString& Label, double X, double Y, float Size, FLinearColor Color, bool Bold)
    {
        const FSlateFontInfo Font(UEngine::GetMediumFont(), Size * S * .75, Bold ? TEXT("Bold") : TEXT("Regular"));
        FCanvasTextItem Item({X*S, Y*S}, FText::FromString(Label), Font, Color);
        Item.bCentreY = true;
        Canvas.DrawItem(Item);
    };
    const auto Project = [&](FVector P) { return FVector2D(Canvas.Project(P + FVector(0,0,7))) / S; };
    for (int32 Pass = 0; Pass < 2; ++Pass)
    for (int32 I = 1; I < Route.Num(); ++I)
    {
        FCanvasLineItem Segment(Project(Route[I-1])*S, Project(Route[I])*S);
        Segment.SetColor(Pass ? Mint : Navy * .9f);
        Segment.LineThickness = (Pass ? 4 : 8)*S;
        Canvas.DrawItem(Segment);
    }
    for (FVector P : Route)
    {
        const FVector2D V = Project(P);
        Box(V.X-7, V.Y-7, 14, 14, Navy);
        Box(V.X-4, V.Y-4, 8, 8, White);
    }
    if (!bOverlay) return;
    for (FVector P : {Field->RouteStart, Field->RouteEnd})
    {
        const FVector2D V = Project(P);
        Box(V.X-16, V.Y-16, 32, 32, Navy);
        Text(P.X < 0 ? TEXT("A") : TEXT("B"), V.X-7, V.Y, 20, Mint, true);
    }
    const double Y = Canvas.SizeY / S - 100;
    Box(0, Y, 1600, 100, Navy.CopyWithNewOpacity(.96f));
    Text(TEXT("TrailLab"), 38, Y+34, 28, White, true);
    Text(TEXT("OpenFootpaths"), 39, Y+67, 16, Mint, true);
    Text(TEXT("1   Upper +5       2   Lower +5       G   Regrow       Space   Route       S   Save       L   Load       C   Clear       H   Hide"),
        286, Y+34, 20, White, true);
    Text(bShowRoute && Route.IsEmpty() ? TEXT("No connected path yet. Add walks on either fork.") : Message,
        286, Y+68, 18, Mint, false);
}
