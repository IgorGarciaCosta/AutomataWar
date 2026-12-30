#include "TableObstacle.h"

#include "AWVisualTypes.h"
#include "AWRetroStyle.h"
#include "AutomataWar/Core/AutomataRules.h"
#include "AutomataWar/UI/TableObstacleHealthWidget.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

ATableObstacle::ATableObstacle()
{
    PrimaryActorTick.bCanEverTick = false;
    MaxHealth = Automata::ObstacleMaxHealth;
    CurrentHealth = MaxHealth;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(SceneRoot);

    ObstacleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ObstacleMesh"));
    ObstacleMesh->SetupAttachment(SceneRoot);
    ObstacleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ObstacleMesh->SetRelativeLocation(FVector(0.f, 0.f, 20.f));
    ObstacleMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 0.4f));
    ObstacleMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));

    PanelTrim = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("PanelTrim"));
    PanelTrim->SetupAttachment(SceneRoot);
    PanelTrim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PanelTrim->SetCastShadow(false);

    HealthWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthWidget"));
    HealthWidget->SetupAttachment(SceneRoot);
    HealthWidget->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
    HealthWidget->SetWidgetSpace(EWidgetSpace::Screen);
    HealthWidget->SetDrawSize(FVector2D(90.f, 10.f));
    HealthWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    ObstacleMaterial = LoadObject<UMaterialInterface>(nullptr, AWVisualAssets::M_Robot);
    ExplosionEffect = LoadObject<UNiagaraSystem>(nullptr, AWVisualAssets::NS_Destruction);
}

void ATableObstacle::OnConstruction(const FTransform &Transform)
{
    Super::OnConstruction(Transform);
    HealthWidget->SetWidgetClass(HealthWidgetClass);
}

void ATableObstacle::BeginPlay()
{
    Super::BeginPlay();
    HealthWidget->SetWidgetClass(HealthWidgetClass);
    RefreshHealthWidget();
}

void ATableObstacle::InitializeObstacle(int32 InCellIndex, const FLinearColor &InColor, int32 InVisualVariant, EAWArenaTheme Theme, FLinearColor BorderColor, FLinearColor AccentColor, UStaticMesh* AuthoredMesh, UMaterialInterface* AuthoredMaterial)
{
    CellIndex = InCellIndex;

    const int32 VisualVariant = FMath::Abs(InVisualVariant) % 4;
    // Author-selected geometry is presentation only. Fit the source proportions
    // inside the original cell and keep the bottom on the board.
    if (AuthoredMesh && AuthoredMaterial)
    {
        const FBox Bounds = AuthoredMesh->GetBoundingBox();
        const FVector Size = Bounds.GetSize();
        const float Longest = FMath::Max(Size.X, Size.Y);
        if (Longest > KINDA_SMALL_NUMBER && Bounds.IsValid)
        {
            const float ScaleFactor = (0.88f * AWVisualConfig::CellSize) / Longest;
            const FRotator Facing(0.f, (VisualVariant == 2 || VisualVariant == 3) ? 90.f : 0.f, 0.f);
            const FVector Center = Bounds.GetCenter();
            const FVector OriginOffset(-Center.X * ScaleFactor, -Center.Y * ScaleFactor, -Bounds.Min.Z * ScaleFactor);
            ObstacleMesh->SetStaticMesh(AuthoredMesh);
            ObstacleMesh->SetRelativeScale3D(FVector(ScaleFactor));
            ObstacleMesh->SetRelativeRotation(Facing);
            ObstacleMesh->SetRelativeLocation(Facing.RotateVector(OriginOffset) + FVector(0.f, 0.f, 0.5f));
            for (int32 Slot=0; Slot<ObstacleMesh->GetNumMaterials(); ++Slot)
                ObstacleMesh->SetMaterial(Slot, AuthoredMaterial);
            HealthWidget->SetRelativeLocation(FVector(0.f, 0.f, Size.Z * ScaleFactor + 20.f));
            PanelTrim->ClearAllMeshSections();
            ResetHealth();
            return;
        }
    }
    const FVector VariantScales[] = {
        FVector(0.82f, 0.82f, 0.56f),
        FVector(0.88f, 0.48f, 0.52f),
        FVector(0.48f, 0.88f, 0.52f),
        FVector(0.62f, 0.62f, 0.72f)};
    FVector Scale = VariantScales[VisualVariant];
    if (Theme == EAWArenaTheme::Holographic)
        Scale.Z *= 0.65f;
    else if (Theme == EAWArenaTheme::Arcade)
        Scale = FVector(0.76f,0.76f,0.58f + 0.08f*(VisualVariant%2));
    if (AuthoredMesh)
        ObstacleMesh->SetStaticMesh(AuthoredMesh);
    ObstacleMesh->SetRelativeScale3D(Scale);
    ObstacleMesh->SetRelativeLocation(FVector(0.f, 0.f, Scale.Z * 50.f));
    HealthWidget->SetRelativeLocation(FVector(0.f, 0.f, Scale.Z * 100.f + 20.f));

    if (AuthoredMaterial)
    {
        // The imported kit uses fixed UVs; avoid replacing its painted palette.
        for (int32 Slot = 0; Slot < ObstacleMesh->GetNumMaterials(); ++Slot)
            ObstacleMesh->SetMaterial(Slot, AuthoredMaterial);
    }
    else if (ObstacleMaterial)
    {
        ObstacleMesh->SetMaterial(0, ObstacleMaterial);
        DynamicMaterial = ObstacleMesh->CreateDynamicMaterialInstance(0);
        if (DynamicMaterial)
        {
            DynamicMaterial->SetVectorParameterValue(TEXT("BaseColor"),InColor * 0.78f);
            DynamicMaterial->SetVectorParameterValue(TEXT("EmissiveColor"),FLinearColor::Black);
            DynamicMaterial->SetScalarParameterValue(TEXT("Roughness"),0.82f);
            DynamicMaterial->SetScalarParameterValue(TEXT("Metallic"),0.12f);
        }
    }

    const float X = Scale.X * 50.f, Y = Scale.Y * 50.f, Z = Scale.Z * 100.f + 0.8f;
    AWRetro::FPanels Border, Slots;
    Border.Rect(-X+3.f, -Y+3.f, X-3.f, -Y+5.f, Z);
    Border.Rect(-X+3.f, Y-5.f, X-3.f, Y-3.f, Z);
    Border.Rect(-X+3.f, -Y+5.f, -X+5.f, Y-5.f, Z);
    Border.Rect(X-5.f, -Y+5.f, X-3.f, Y-5.f, Z);
    for (int32 I = 0; I < 3; ++I)
    {
        const float P = -X*0.45f + I*X*0.36f;
        Slots.Rect(P-1.8f, -Y*0.46f, P+1.8f, Y*0.46f, Z);
    }
    PanelTrim->ClearAllMeshSections();
    if (Theme == EAWArenaTheme::Arcade)
    {
        for (int32 I=0;I<3;++I)
            for (int32 J=0;J<3;++J)
                if ((I+J)%2 == 0)
                    Slots.Rect(-X+9.f+I*16.f,-Y+9.f+J*16.f,-X+17.f+I*16.f,-Y+17.f+J*16.f,Z+0.2f);
    }
    // Authored geometry and texture supply the details; retain only the fallback trim.
    if (!AuthoredMesh || !AuthoredMaterial)
    {
        Border.Apply(PanelTrim, 0, BorderColor, Theme == EAWArenaTheme::Holographic ? 0.10f : 0.07f, 0.88f);
        Slots.Apply(PanelTrim, 1, AccentColor, Theme == EAWArenaTheme::Industrial ? 0.035f : 0.055f, 0.8f);
    }
    ResetHealth();
}

void ATableObstacle::SetHealth(int32 NewHealth)
{
    const int32 ClampedHealth = FMath::Clamp(NewHealth, 0, MaxHealth);
    const bool bWasAlive = CurrentHealth > 0;
    CurrentHealth = ClampedHealth;

    if (bDestroyed && CurrentHealth > 0)
    {
        bDestroyed = false;
        ObstacleMesh->SetVisibility(true);
        PanelTrim->SetVisibility(true);
        HealthWidget->SetVisibility(true);
    }

    RefreshHealthWidget();
    if (bWasAlive && CurrentHealth == 0)
        Explode();
}

void ATableObstacle::ResetHealth()
{
    bDestroyed = false;
    CurrentHealth = MaxHealth;
    ObstacleMesh->SetVisibility(true);
    PanelTrim->SetVisibility(true);
    HealthWidget->SetVisibility(true);
    RefreshHealthWidget();
}

void ATableObstacle::RefreshHealthWidget()
{
    HealthWidget->InitWidget();
    if (UTableObstacleHealthWidget *Widget = Cast<UTableObstacleHealthWidget>(HealthWidget->GetUserWidgetObject()))
        Widget->SetHealthPercent(MaxHealth > 0 ? static_cast<float>(CurrentHealth) / MaxHealth : 0.f);
}

void ATableObstacle::Explode()
{
    bDestroyed = true;
    if (ExplosionEffect)
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ExplosionEffect, GetActorLocation());

    ObstacleMesh->SetVisibility(false);
    PanelTrim->SetVisibility(false);
    HealthWidget->SetVisibility(false);
}
