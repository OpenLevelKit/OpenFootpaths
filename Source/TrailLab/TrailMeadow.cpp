#include "TrailLabMode.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "LandscapeProxy.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

// The host owns the art. The plugin supplies one world-space mask.
void ATrailLabMode::BuildMeadow()
{
    UWorld* World = GetWorld();
    // The mobile Landscape permutations can display the base layer while ignoring
    // live material overrides. Crossing is flat, so draw the same graph on two
    // triangles there. The desktop editor still exercises an actual Landscape.
#if defined(PLATFORM_WASM) && PLATFORM_WASM
    const bool bMesh = true;
#else
    const bool bMesh = World->GetFeatureLevel() == ERHIFeatureLevel::ES3_1;
#endif
    for (TActorIterator<ALandscapeProxy> It(World); It; ++It)
    {
        if (bMesh) It->SetActorHiddenInGame(true);
        else if (Field->BindLandscape(*It))
            UE_LOG(LogTemp, Display, TEXT("TrailLab bound Landscape"));
    }
    if (bMesh)
    {
        auto* Ground = NewObject<UProceduralMeshComponent>(Field);
        Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Ground->SetCastShadow(false);
        const TArray<FVector> Corners{{-5000,-5000,0},{5000,-5000,0},{5000,5000,0},{-5000,5000,0}};
        TArray<FVector> Up;
        Up.Init(FVector::UpVector, Corners.Num());
        Ground->CreateMeshSection(0, Corners, {0,2,1, 0,3,2}, Up, {}, {}, {}, false);
        auto* Meadow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/TrailLab/M_Meadow.M_Meadow"));
        if (!Meadow || !Field->BindMaterial(Ground->CreateDynamicMaterialInstance(0, Meadow)))
            UE_LOG(LogTemp, Fatal, TEXT("TrailLab could not bind the meadow"));
        Ground->RegisterComponent();
        UE_LOG(LogTemp, Display, TEXT("TrailLab bound ground mesh"));
    }

    for (int32 I = 0; I < 2; ++I)
    {
        auto* Light = CastChecked<UDirectionalLightComponent>(World->SpawnActor<ADirectionalLight>()->GetLightComponent());
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetWorldRotation(I ? FRotator(-65, -110, 0) : FRotator(bMesh ? -54 : -35, 52, 0));
        Light->SetLightColor(I ? FLinearColor(0.68f, 0.82f, 1) : FLinearColor(1, 0.88f, 0.71f));
        Light->SetIntensity(I ? 1.15f : (bMesh ? 3.45f : 4.5f));
        Light->SetCastShadows(I == 0);
        Light->SetLightSourceAngle(3.f);
    }

    FRandomStream RNG(157);
    TArray<FVector> Points, Normals;
    TArray<FVector2D> UV;
    TArray<FColor> Colors;
    TArray<int32> Indices;
    auto Pebble = [&](FVector P, FVector Scale, FLinearColor Tint)
    {
        constexpr int32 Sides = 9;
        FVector Rings[4][Sides];
        const double Radius[] = {0.8, 1, 0.88, 0.55};
        const double Elevation[] = {-.6, .1, .66, .95};
        const double Phase = RNG.FRandRange(-.4f,.4f);
        const auto Face = [&](FVector A, FVector B, FVector C)
        {
            const FVector Normal = FVector::CrossProduct(B-A, C-A).GetSafeNormal();
            const int32 K = Points.Num();
            for (const FVector& V : {A,B,C})
            {
                Points.Add(V);
                Normals.Add((Normal + (V-P).GetSafeNormal() * .32).GetSafeNormal());
                Colors.Add(Tint.ToFColor(false));
            }
            Indices.Append({K,K+2,K+1});
        };
        for (int32 I = 0; I < Sides; ++I)
        {
            const double Angle = Phase + I * UE_TWO_PI / Sides;
            const FVector D(FMath::Cos(Angle), FMath::Sin(Angle), 0);
            const double Shape = RNG.FRandRange(.84f, 1.09f);
            for (int32 J = 0; J < 4; ++J)
            {
                FVector V = D * (Radius[J] * Shape * RNG.FRandRange(.94f, 1.06f));
                V.Z = Elevation[J] + RNG.FRandRange(-.07f,.07f) - V.X * .18;
                V.Y += V.Z * .16;
                Rings[J][I] = P + V * Scale * 50.;
            }
        }
        for (int32 I = 0; I < Sides; ++I)
        {
            const int32 Next = (I+1) % Sides;
            for (int32 J = 0; J < 3; ++J)
            {
                Face(Rings[J][I], Rings[J][Next], Rings[J+1][Next]);
                Face(Rings[J][I], Rings[J+1][Next], Rings[J+1][I]);
            }
            Face(Rings[3][I], Rings[3][Next], P + FVector(0, 0, Scale.Z*51.));
        }
    };
    const FLinearColor Rock(.22f, .211f, .19f);
    Pebble({-48, 6, 15}, {2.19, 2.93, 2.07}, Rock);
    Pebble({80, -51, 3}, {1.85, 1.77, 1.83}, Rock * .78f);
    Pebble({78, 91, 4}, {1.27, .98, .86}, Rock * 1.19f);
    for (int32 I = 0; I < 26; ++I)
    {
        const float Angle = RNG.FRand() * UE_TWO_PI;
        const float Size = RNG.FRandRange(0.08f, 0.45f);
        const FVector P(FMath::Sin(Angle), FMath::Cos(Angle), 0);
        Pebble(P * RNG.FRandRange(140, 189), FVector(1, .74, .65) * Size, Rock * RNG.FRandRange(0.64f, 1.4f));
    }

    auto* Stone = NewObject<UProceduralMeshComponent>(Field);
    Stone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Stone->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/TrailLab/M_Pigment.M_Pigment")));
    Stone->CreateMeshSection(0, Points, Indices, Normals, {}, Colors, {}, false);
    Stone->RegisterComponent();
    Points.Reset();
    Normals.Reset();
    Indices.Reset();
    Colors.Reset();
    for (int32 I = 0; I < 25500; ++I)
    {
        const FVector Center(RNG.FRandRange(-1850, 1850), RNG.FRandRange(-1180, 1180), -2);
        const FVector2D XY(Center);
        const double Patch = FMath::Clamp(.43 + .66 * FMath::PerlinNoise2D(XY * .006) +
            .31 * FMath::PerlinNoise2D(XY * .024), 0., 1.);
        const FLinearColor Tip = FMath::Lerp(FLinearColor(.04f, .111f, .046f), FLinearColor(.254f, .32f, .067f), float(Patch));
        const double Size = RNG.FRandRange(10, 25) * (.67 + .73 * Patch);
        for (int32 Blade = 0; Blade < 3; ++Blade)
        {
            const double Angle = RNG.FRand() * UE_TWO_PI;
            const FVector Out(FMath::Sin(Angle), FMath::Cos(Angle), 0);
            const FVector Stem = Center + Out * (Size * .25);
            const FVector Half = FVector(Out.Y, -Out.X, 0) * (Size * .105);
            const FVector End = Stem + (Out * .46 + FVector::UpVector) * Size;
            const int32 N = Points.Num();
            for (FVector Point : {Stem - Half, Stem + Half, End})
            {
                Points.Add(Point);
                Normals.Add((FVector::UpVector + .31 * Out).GetSafeNormal());
                Colors.Add((Point.Z > 0 ? Tip : Tip * .42f).ToFColor(false));
                UV.Emplace(Point.Z + 2, Out.X);
            }
            Indices.Append({N, N + 1, N + 2});
        }
    }
    auto* Grass = NewObject<UProceduralMeshComponent>(Field);
    auto* Blades = UMaterialInstanceDynamic::Create(
        LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/TrailLab/M_Sprouts.M_Sprouts")), Grass);
    Grass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Grass->SetCastShadow(false);
    Grass->SetMaterial(0, Blades);
    Grass->CreateMeshSection(0, Points, Indices, Normals, UV, Colors, {}, false);
    Grass->RegisterComponent();
    Field->BindMaterial(Blades);

    const FVector Eye(0, 1540, 2260);
    auto* Camera = World->SpawnActor<ACameraActor>(Eye, (-Eye).Rotation());
    View = Camera->GetCameraComponent();
    View->SetAspectRatio(16.f / 9.f);
    View->SetConstraintAspectRatio(false);
    View->bOverrideAspectRatioAxisConstraint = true;
    View->SetFieldOfView(55);
    World->GetFirstPlayerController()->SetViewTarget(Camera);
}
