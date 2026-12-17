#include "TrailLabMode.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FootpathWalkerComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
constexpr double HalfLife = 5.0;
constexpr double PanelHeight = 112;
constexpr float Radii[] = {46, 88, 148};
constexpr const TCHAR* BrushNames[] = {TEXT("W   Slim"), TEXT("W   Medium"), TEXT("W   Wide")};
struct FTrailButton
{
    FKey Key;
    const TCHAR* Label;
    int32 X;
    int32 Width;
};

// One geometry table for mouse input and drawing, in 1600-wide design units.
const FTrailButton Buttons[] = {
    {EKeys::W, TEXT(""), 213, 147},
    {EKeys::R, TEXT("R   Grow"), 368, 136},
    {EKeys::G, TEXT("G   Halve"), 512, 128},
    {EKeys::One, TEXT("1   Upper +5"), 648, 137},
    {EKeys::Two, TEXT("2   Lower +5"), 793, 137},
    {EKeys::SpaceBar, TEXT("Space   Route"), 938, 160},
    {EKeys::S, TEXT("S   Save"), 1106, 106},
    {EKeys::L, TEXT("L   Load"), 1220, 106},
    {EKeys::Z, TEXT("Z   Undo"), 1334, 109},
    {EKeys::C, TEXT("C   Clear"), 1451, 118},
};
}

void ATrailLabMode::Remember()
{
    BeforeEdit = Field->MakeSnapshot();
    bCanUndo = true;
    AgeSeconds = 0;
    RestSeconds = 1.5;
}

void ATrailLabMode::Grow(float Seconds)
{
    if (!bGrowing || !bWorn || bStroke) return;
    const double Delta = FMath::Max(0., double(Seconds) - RestSeconds);
    RestSeconds = FMath::Max(0., RestSeconds - Seconds);
    AgeSeconds += Delta;
    // Fade at 5 Hz. Preserve elapsed time on slow frames. No mask uploads on fresh grass.
    if (AgeSeconds < .2) return;
    Field->Regrow(Field->GetSettings().HalfLifeSeconds * (AgeSeconds / HalfLife));
    AgeSeconds = 0;
    Refresh();
}

void ATrailLabMode::Edit(FKey Key)
{
    if (Key == EKeys::W)
    {
        Brush = (Brush + 1) % UE_ARRAY_COUNT(Radii);
        Walker->RadiusCm = Radii[Brush];
        Message = TEXT("Drag to paint with this width");
    }
    else if (Key == EKeys::R)
    {
        bGrowing = !bGrowing;
        Message = bGrowing ? TEXT("Recovery resumes when you stop drawing") : TEXT("Automatic recovery paused");
    }
    else if (Key == EKeys::SpaceBar)
    {
        bShowRoute = !bShowRoute;
        Message = bShowRoute ? TEXT("Following the worn route from A to B") : TEXT("Route hidden");
    }
    else if (Key == EKeys::S)
    {
        Saved = Field->MakeSnapshot();
        bCanRestore = true;
        Message = TEXT("Saved in memory for this session");
    }
    else if (Key == EKeys::L)
    {
        if (bCanRestore)
        {
            Remember();
            bWorn = Field->RestoreSnapshot(Saved);
            Message = bWorn ? TEXT("Restored the saved meadow") : TEXT("Could not restore the meadow");
        }
        else Message = TEXT("Press S to save a meadow first");
    }
    else if (Key == EKeys::Z)
    {
        if (bCanUndo && Field->RestoreSnapshot(BeforeEdit))
        {
            bCanUndo = false;
            bWorn = true;
            AgeSeconds = 0;
            RestSeconds = 1.5;
            Message = TEXT("Undid the last edit");
        }
        else Message = TEXT("No edit to undo");
    }
    else
    {
        Remember();
        if (Key == EKeys::C) Reset();
        else if (Key == EKeys::G)
        {
            Field->Regrow(Field->GetSettings().HalfLifeSeconds);
            Message = TEXT("Halved the remaining wear");
        }
        else Walk(Key == EKeys::One, 5);
    }
    Refresh();
}

void ATrailLabMode::React(APlayerController& Player, float Seconds)
{
    if (Player.WasInputKeyJustPressed(EKeys::H)) bOverlay = !bOverlay;
    int32 Width, Height;
    Player.GetViewportSize(Width, Height);
    const double S = Width / 1600.;
    float X = 0, Y = 0;
    const bool bInside = Player.GetMousePosition(X, Y) && X >= 0 && X < Width && Y >= 0 && Y < Height;
    const double PanelY = (Y - Height) / S + PanelHeight;
    const bool bToolbar = bInside && bOverlay && PanelY >= 0;
    const bool bDown = Player.IsInputKeyDown(EKeys::LeftMouseButton);
    if (!bDown) bWaitForRelease = false;
    Hover = INDEX_NONE;
    for (int32 I = 0; I < UE_ARRAY_COUNT(Buttons); ++I)
    {
        const FTrailButton& Button = Buttons[I];
        if (bToolbar && PanelY >= 14 && PanelY <= 64 && X/S >= Button.X && X/S < Button.X + Button.Width)
            Hover = I;
        if (Player.WasInputKeyJustPressed(Button.Key) ||
            (Hover == I && Player.WasInputKeyJustPressed(EKeys::LeftMouseButton)))
        {
            Edit(Button.Key);
            bWaitForRelease = bDown;
            break;
        }
    }

    FVector Eye, Direction;
    if (bDown && (!bInside || bToolbar)) bWaitForRelease = true;
    if (bDown && !bWaitForRelease && Player.DeprojectScreenPositionToWorld(X, Y, Eye, Direction) && Direction.Z < -.001)
    {
        const FVector Point = Eye - Direction * (Eye.Z / Direction.Z);
        if (Field->ContainsGroundPoint(Point))
        {
            if (!bStroke) Remember();
            bStroke = true;
            if (Walker->SubmitContact(Point))
            {
                bWorn = true;
                bShowRoute = false;
                Route.Reset();
                Message = TEXT("Connect A to B around the rock, then press Space");
            }
            return;
        }
    }
    if (bStroke) Walker->BreakTrail();
    bStroke = false;
    Grow(Seconds);
}

void ATrailLabHUD::DrawHUD()
{
    Super::DrawHUD();
    if (Canvas)
        if (auto* Mode = GetWorld()->GetAuthGameMode<ATrailLabMode>()) Mode->Draw(*Canvas);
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
    auto Text = [&](const FString& Label, double X, double Y, float Size, FLinearColor Color, bool Bold, bool Center = false)
    {
        const FSlateFontInfo Font(UEngine::GetMediumFont(), Size * S * .75, Bold ? TEXT("Bold") : TEXT("Regular"));
        FCanvasTextItem Item({X*S, Y*S}, FText::FromString(Label), Font, Color);
        Item.bCentreY = true;
        Item.bCentreX = Center;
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
        Box(V.X-19, V.Y-19, 38, 38, Navy);
        Text(P.X < 0 ? TEXT("A") : TEXT("B"), V.X, V.Y, 22, Mint, true, true);
    }
    const double Y = Canvas.SizeY / S - PanelHeight;
    Box(0, Y, 1600, PanelHeight, Navy.CopyWithNewOpacity(.96f));
    Text(TEXT("TrailLab"), 30, Y+41, 30, White, true);
    Text(TEXT("OpenFootpaths"), 31, Y+79, 16, Mint, true);
    for (int32 I = 0; I < UE_ARRAY_COUNT(Buttons); ++I)
    {
        const FTrailButton& B = Buttons[I];
        const bool Active = (B.Key == EKeys::R && bGrowing) || (B.Key == EKeys::SpaceBar && bShowRoute);
        const TCHAR* Label = B.Key == EKeys::W ? BrushNames[Brush] : B.Label;
        Box(B.X, Y+14, B.Width, 50, Active ? Mint : FLinearColor(I == Hover ? FColor(65,93,92) : FColor(37,59,63)));
        Text(Label, B.X + B.Width * .5, Y+39, 17, Active ? Navy : White, true, true);
    }
    Text(bShowRoute && Route.IsEmpty() ? TEXT("No route yet. Draw a continuous path from A to B.") : Message,
        214, Y+87, 17, White, false);
    Text(bGrowing ? TEXT("Wear halves every 5 seconds") : TEXT("Automatic recovery off"), 985, Y+87, 17, Mint, false);
    Text(TEXT("H   Hide controls"), 1401, Y+87, 17, White, false);
}
