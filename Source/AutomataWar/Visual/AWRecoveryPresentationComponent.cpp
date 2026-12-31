#include "AWRecoveryPresentationComponent.h"
#include "AWVisualTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

UAWRecoveryPresentationComponent::UAWRecoveryPresentationComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UAWRecoveryPresentationComponent::Configure(FVector CellCenter, FLinearColor Accent, int32 X, int32 Y)
{
    Clear();
    Center = CellCenter;
    Center.Z = AWVisualConfig::FloorZ + 5.f;
    TargetX = X;
    TargetY = Y;
    AActor* Owner = GetOwner();
    // CC0 supply crate reduced to 608 triangles; preserve the base offset when bobbing.
    UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/Art/Meshes/Recovery/SM_RecoveryArtifactLow/StaticMeshes/SM_RecoveryArtifactLow.SM_RecoveryArtifactLow"));
    if (Mesh)
    {
        Artifact = NewObject<UStaticMeshComponent>(Owner);
        Artifact->SetupAttachment(Owner->GetRootComponent());
        Artifact->SetStaticMesh(Mesh);
        Artifact->SetMobility(EComponentMobility::Movable);
        Artifact->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Owner->AddInstanceComponent(Artifact);
        Artifact->RegisterComponent();
        const float Extent = Mesh->GetBounds().BoxExtent.GetMax() * 2.f;
        const float Scale = AWVisualConfig::CellSize * 0.65f / FMath::Max(1.f, Extent);
        Artifact->SetWorldScale3D(FVector(Scale));
        BaseOffset = (Mesh->GetBounds().BoxExtent.Z - Mesh->GetBounds().Origin.Z) * Scale;
        Artifact->SetWorldLocation(Center + FVector(0,0,BaseOffset + 22.f));
    }
    Ring = NewObject<UProceduralMeshComponent>(Owner);
    Ring->SetupAttachment(Owner->GetRootComponent());
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ring->SetCastShadow(false);
    Ring->SetMobility(EComponentMobility::Movable);
    Owner->AddInstanceComponent(Ring);
    Ring->RegisterComponent();
    TArray<FVector> Vertices;
    TArray<int32> Indices;
    constexpr int32 Segments = 40;
    const float Radius = AWVisualConfig::CellSize * 0.42f;
    for (int32 I = 0; I < Segments; ++I)
    {
        const float Angle = 2.f * PI * I / Segments;
        const FVector Direction(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
        Vertices.Add(Direction * (Radius - 5.f));
        Vertices.Add(Direction * Radius);
        const int32 A = I*2, B = ((I+1)%Segments)*2;
        Indices.Append({A,B,A+1,A+1,B,B+1,A,A+1,B,A+1,B+1,B});
    }
    Ring->CreateMeshSection_LinearColor(0, Vertices, Indices, {}, {}, {}, {}, false);
    Ring->SetWorldLocation(Center);
    if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, AWVisualAssets::M_Effect))
    {
        RingMaterial = UMaterialInstanceDynamic::Create(Base, Ring);
        RingMaterial->SetVectorParameterValue(TEXT("EmissiveColor"), Accent * 2.f);
        RingMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.8f);
        Ring->SetMaterial(0, RingMaterial);
    }
    SetComponentTickEnabled(true);
}
void UAWRecoveryPresentationComponent::SetCollected(int32 X, int32 Y, int32 HP)
{
    if (TargetX == INDEX_NONE)
        return;
    const bool bReached = HP > 0 && X == TargetX && Y == TargetY;
    if (bReached == bCollected)
        return;
    bCollected = bReached;
    Burst = 0.f;
    if (Artifact)
        Artifact->SetVisibility(!bCollected);
    if (Ring)
    {
        Ring->SetVisibility(true);
        Ring->SetWorldScale3D(FVector(1.f));
    }
}
void UAWRecoveryPresentationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Function)
{
    Super::TickComponent(DeltaTime, TickType, Function);
    Clock += DeltaTime;
    if (!bCollected)
    {
        if (Artifact)
        {
            Artifact->SetWorldLocation(Center + FVector(0,0,BaseOffset + 24.f + 8.f * FMath::Sin(Clock * 2.f)));
            Artifact->SetWorldRotation(FRotator(0.f, Clock * 32.f, 0.f));
        }
        if (RingMaterial)
            RingMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.65f + 0.2f * FMath::Sin(Clock * 3.f));
    }
    else if (Ring)
    {
        Burst += DeltaTime;
        const float Alpha = FMath::Clamp(Burst / 0.75f, 0.f, 1.f);
        Ring->SetWorldScale3D(FVector(1.f + Alpha * 2.4f, 1.f + Alpha * 2.4f, 1.f));
        if (RingMaterial)
            RingMaterial->SetScalarParameterValue(TEXT("Opacity"), 1.f - Alpha);
        if (Alpha >= 1.f)
            Ring->SetVisibility(false);
    }
}
void UAWRecoveryPresentationComponent::Clear()
{
    SetComponentTickEnabled(false);
    if (Artifact) Artifact->DestroyComponent();
    if (Ring) Ring->DestroyComponent();
    Artifact = nullptr;
    Ring = nullptr;
    RingMaterial = nullptr;
    TargetX = TargetY = INDEX_NONE;
    Clock = Burst = 0.f;
    bCollected = false;
}
void UAWRecoveryPresentationComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Clear();
    Super::EndPlay(Reason);
}
