#include "AWExtractionPresentationComponent.h"
#include "AWTankActor.h"
#include "AWVisualTypes.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
    UProceduralMeshComponent* MakeMesh(AActor* Owner, const TArray<FVector>& Vertices, const TArray<int32>& Triangles)
    {
        UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Owner);
        Mesh->SetupAttachment(Owner->GetRootComponent());
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->SetReceivesDecals(false);
        Mesh->SetMobility(EComponentMobility::Movable);
        Owner->AddInstanceComponent(Mesh);
        Mesh->RegisterComponent();
        Mesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, {}, {}, {}, {}, false);
        return Mesh;
    }

    UMaterialInstanceDynamic* MakeMaterial(UProceduralMeshComponent* Mesh, const TCHAR* Path, FLinearColor Color, float Opacity)
    {
        UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Path);
        if (!Base)
            return nullptr;
        UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Mesh);
        Material->SetVectorParameterValue(TEXT("EmissiveColor"), Color);
        Material->SetVectorParameterValue(TEXT("ShieldColor"), Color);
        Material->SetScalarParameterValue(TEXT("Opacity"), Opacity);
        Mesh->SetMaterial(0, Material);
        return Material;
    }
}

UAWExtractionPresentationComponent::UAWExtractionPresentationComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UAWExtractionPresentationComponent::Configure(FVector CellCenter, FLinearColor ThemeAccent, float BeamHeight)
{
    Clear();
    Center = CellCenter;
    Center.Z = AWVisualConfig::FloorZ + 4.f;
    Color = ThemeAccent;
    Height = BeamHeight;
    PulseTime = 0.f;
    const float H = AWVisualConfig::CellSize * 0.46f;
    // A single board-aligned luminous square on the floor.
    Tile = MakeMesh(GetOwner(), {{-H,-H,0}, {H,-H,0}, {H,H,0}, {-H,H,0}},
                    {0,2,1,0,3,2,0,1,2,0,2,3});
    Tile->SetWorldLocation(Center);
    TileMaterial = MakeMaterial(Tile, AWVisualAssets::M_Effect, Color * 0.8f, 0.65f);
    SetComponentTickEnabled(true);
}

bool UAWExtractionPresentationComponent::BeginAbduction(AAWTankActor* Tank)
{
    if (!Tile || !Tank || bPlaying)
        return false;
    ExtractedTank = Tank;
    OriginalTankTransform = Tank->GetActorTransform();
    Tank->SetActiveIndicator(false);
    Tank->SetActorTickEnabled(false);
    // A tapered translucent beam: wide at the extraction tile, narrow overhead.
    const int32 Segments = 32;
    TArray<FVector> Vertices;
    TArray<int32> Indices;
    for (int32 I = 0; I < Segments; ++I)
    {
        const float Angle = 2.f * PI * I / Segments;
        const FVector Direction(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
        Vertices.Add(Direction * 72.f);
        Vertices.Add(Direction * 10.f + FVector(0,0,Height));
        const int32 A = I*2, B = ((I+1) % Segments)*2;
        Indices.Append({A,B,A+1,A+1,B,B+1,A,A+1,B,A+1,B+1,B});
    }
    Beam = MakeMesh(GetOwner(), Vertices, Indices);
    Beam->SetWorldLocation(Center);
    Beam->SetTranslucentSortPriority(3);
    BeamMaterial = MakeMaterial(Beam, AWVisualAssets::M_ShieldEnergy, Color * 0.55f, 0.12f);
    Elapsed = 0.f;
    bPlaying = true;
    SetComponentTickEnabled(true);
    return true;
}

void UAWExtractionPresentationComponent::TickComponent(float DT, ELevelTick TickType, FActorComponentTickFunction* Function)
{
    Super::TickComponent(DT, TickType, Function);
    PulseTime += DT;
    const float Pulse = 0.5f + 0.5f * FMath::Sin(PulseTime * 2.f * PI / 1.4f);
    if (TileMaterial)
    {
        TileMaterial->SetVectorParameterValue(TEXT("EmissiveColor"), Color * FMath::Lerp(0.08f, 1.0f, Pulse));
        TileMaterial->SetScalarParameterValue(TEXT("Opacity"), FMath::Lerp(0.08f, 0.72f, Pulse));
    }
    if (!bPlaying || !ExtractedTank)
        return;
    Elapsed += DT;
    constexpr float Warmup = 0.4f, LiftDuration = 2.3f, Fade = 0.3f;
    const float Lift = FMath::Clamp((Elapsed - Warmup) / LiftDuration, 0.f, 1.f);
    const float Alpha = FMath::InterpEaseIn(0.f, 1.f, Lift, 1.65f);
    const float BeamOpacity = FMath::Clamp(Elapsed / Warmup, 0.f, 1.f) *
        (1.f - FMath::Clamp((Elapsed - Warmup - LiftDuration) / Fade, 0.f, 1.f));
    if (BeamMaterial)
    {
        BeamMaterial->SetScalarParameterValue(TEXT("Opacity"), BeamOpacity * 0.12f);
        BeamMaterial->SetVectorParameterValue(TEXT("ShieldColor"), Color * BeamOpacity * 0.75f);
    }
    const FVector Base(Center.X, Center.Y, AWVisualConfig::RobotZ);
    ExtractedTank->SetActorLocation(FMath::Lerp(OriginalTankTransform.GetLocation(), Base, FMath::Clamp(Elapsed/Warmup,0.f,1.f)) +
                                    FVector(0,0,Alpha * Height * 1.12f));
    ExtractedTank->SetActorRotation(OriginalTankTransform.Rotator() + FRotator(0, Lift * 810.f, 0));
    if (Lift >= 1.f)
        ExtractedTank->SetActorHiddenInGame(true);
    if (Elapsed >= Warmup + LiftDuration + Fade)
    {
        if (Beam)
            Beam->SetVisibility(false);
        if (Tile)
            Tile->SetVisibility(false);
        bPlaying = false;
        SetComponentTickEnabled(false);
    }
}

void UAWExtractionPresentationComponent::Clear()
{
    if (ExtractedTank)
    {
        ExtractedTank->SetActorTransform(OriginalTankTransform);
        ExtractedTank->SetActorHiddenInGame(false);
        ExtractedTank->SetActorTickEnabled(true);
        ExtractedTank = nullptr;
    }
    if (Beam) Beam->DestroyComponent();
    if (Tile) Tile->DestroyComponent();
    Beam = nullptr;
    Tile = nullptr;
    BeamMaterial = nullptr;
    TileMaterial = nullptr;
    bPlaying = false;
    SetComponentTickEnabled(false);
}

void UAWExtractionPresentationComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Clear();
    Super::EndPlay(Reason);
}
