/**
 * @file AWArenaRenderer.cpp
 * @brief Implementation of the presentation-only arena renderer.
 */

#include "AWArenaRenderer.h"
#include "AWAPItemSpawner.h"
#include "AWCombatEffectsComponent.h"
#include "AWIsometricCamera.h"
#include "AWPlanProjectionComponent.h"
#include "AWTankActor.h"
#include "AWVisualTypes.h"
#include "AWRetroStyle.h"
#include "Components/MeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "TableObstable.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"

namespace
{
    const FName ArenaGroundTag(TEXT("ArenaGround"));
    const FName ArenaFoundationTag(TEXT("ArenaFoundation"));
    const FName ArenaLegacyGridTag(TEXT("ArenaLegacyGrid"));
    const FName ArenaRailSouthTag(TEXT("Rail_South"));
    const FName ArenaRailNorthTag(TEXT("Rail_North"));
    const FName ArenaRailWestTag(TEXT("Rail_West"));
    const FName ArenaRailEastTag(TEXT("Rail_East"));
    const FName ArenaDressingTag(TEXT("ArenaDressing"));
}

AAWArenaRenderer::AAWArenaRenderer()
{
    PrimaryActorTick.bCanEverTick = false;

    USceneComponent *Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    Root->SetMobility(EComponentMobility::Static);

    FloorMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FloorMesh"));
    FloorMesh->SetupAttachment(Root);
    FloorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FloorMesh->bUseComplexAsSimpleCollision = false;

    RetroGrid = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RetroGrid"));
    RetroGrid->SetupAttachment(Root);
    RetroGrid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RetroGrid->SetCastShadow(false);

    RetroFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("RetroFog"));
    RetroFog->SetupAttachment(Root);
    RetroFog->SetFogDensity(0.006f);
    RetroFog->SetFogHeightFalloff(0.35f);
    RetroFog->SetFogInscatteringColor(FLinearColor(0.025f, 0.11f, 0.14f));
    RetroFog->SetFogMaxOpacity(0.08f);
    RetroFog->SetStartDistance(200.f);

    CombatEffects = CreateDefaultSubobject<UAWCombatEffectsComponent>(TEXT("CombatEffects"));
    PlanProjection = CreateDefaultSubobject<UAWPlanProjectionComponent>(TEXT("PlanProjection"));

    ObstacleClass = ATableObstable::StaticClass();
}

void AAWArenaRenderer::BeginPlay()
{
    Super::BeginPlay();
    ResolveTankActors();
    ResolveActionPointItemSpawner();
}

void AAWArenaRenderer::InitializeArena(const Automata::SimConfig &Config,
                                       const TArray<Automata::CellType> &Grid,
                                       const TArray<Automata::SimEvent> &Events)
{
    ClearAllPlanProjections();
    ArenaGridWidth = Config.gridWidth;
    InitialObstacleHealth = Config.initialState.obstacleHealth;
    InitialRobotHealth = Config.initialState.robotHP;
    ResizeArenaPresentation(Config.gridWidth, Config.gridHeight);
    BuildFloorGrid(Config.gridWidth, Config.gridHeight);
    BuildRetroGrid(Config.gridWidth, Config.gridHeight);
    SpawnCoverVisuals(Config.gridWidth, Config.gridHeight, Grid);
    ResetDamagePresentation();
    for (TActorIterator<AAWIsometricCamera> It(GetWorld()); It; ++It)
    {
        It->FrameArena(Config.gridWidth, Config.gridHeight, AWVisualConfig::CellSize);
        break;
    }
    ResolveActionPointItemSpawner();
    if (ActionPointItemSpawner)
        ActionPointItemSpawner->InitializeItems(Config, Grid, Events);
}

void AAWArenaRenderer::ResizeArenaPresentation(int32 Width, int32 Height)
{
    if (!GetWorld() || Width <= 0 || Height <= 0)
        return;

    const float CellSize = AWVisualConfig::CellSize;
    const FVector ArenaOrigin = GetActorLocation();
    const FVector ArenaCenter = ArenaOrigin + FVector(Width * CellSize * 0.5f, Height * CellSize * 0.5f, 0.f);
    const FVector AuthoredCenter = ArenaOrigin + FVector(
                                                     Automata::DefaultGridWidth * CellSize * 0.5f,
                                                     Automata::DefaultGridHeight * CellSize * 0.5f, 0.f);
    const float WidthRatio = static_cast<float>(Width) / Automata::DefaultGridWidth;
    const float HeightRatio = static_cast<float>(Height) / Automata::DefaultGridHeight;
    UMaterialInterface *Industrial = LoadObject<UMaterialInterface>(nullptr, AWVisualAssets::M_Cover);

    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        AActor *Actor = *It;
        FVector Location = Actor->GetActorLocation();
        FVector Scale = Actor->GetActorScale3D();

        if (Actor->ActorHasTag(ArenaGroundTag))
        {
            Actor->SetActorLocation(FVector(ArenaCenter.X, ArenaCenter.Y, Location.Z));
            Actor->SetActorScale3D(FVector(Width * 2.f, Height * 2.f, Scale.Z));
        }
        else if (Actor->ActorHasTag(ArenaFoundationTag))
        {
            Actor->SetActorLocation(FVector(ArenaCenter.X, ArenaCenter.Y, Location.Z));
            Actor->SetActorScale3D(FVector(Width + 2.f, Height + 2.f, Scale.Z));
        }
        else if (Actor->ActorHasTag(ArenaLegacyGridTag))
        {
            // The scalable luminous grid replaces the authored legacy grid at every size.
            Actor->SetActorHiddenInGame(true);
        }
        else if (Actor->ActorHasTag(ArenaRailSouthTag) || Actor->ActorHasTag(ArenaRailNorthTag))
        {
            const bool bNorth = Actor->ActorHasTag(ArenaRailNorthTag);
            Actor->SetActorLocation(FVector(
                ArenaCenter.X, ArenaOrigin.Y + (bNorth ? Height * CellSize + 75.f : -75.f), Location.Z));
            Actor->SetActorScale3D(FVector(Width + 2.f, Scale.Y, Scale.Z));
        }
        else if (Actor->ActorHasTag(ArenaRailWestTag) || Actor->ActorHasTag(ArenaRailEastTag))
        {
            const bool bEast = Actor->ActorHasTag(ArenaRailEastTag);
            Actor->SetActorLocation(FVector(
                ArenaOrigin.X + (bEast ? Width * CellSize + 75.f : -75.f), ArenaCenter.Y, Location.Z));
            Actor->SetActorScale3D(FVector(Scale.X, Height + 2.f, Scale.Z));
        }
        else if (Actor->ActorHasTag(ArenaDressingTag))
        {
            // Preserve authored transforms, but suppress distracting natural scenery in the tactical feed.
            Actor->SetActorHiddenInGame(true);
            const FTransform &AuthoredTransform = AuthoredDressingTransforms.FindOrAdd(
                Actor, Actor->GetActorTransform());
            const FVector AuthoredLocation = AuthoredTransform.GetLocation();
            Actor->SetActorLocation(FVector(
                ArenaCenter.X + (AuthoredLocation.X - AuthoredCenter.X) * WidthRatio,
                ArenaCenter.Y + (AuthoredLocation.Y - AuthoredCenter.Y) * HeightRatio,
                AuthoredLocation.Z));
        }
        const bool bIndustrialSurface = Actor->ActorHasTag(ArenaGroundTag) || Actor->ActorHasTag(ArenaFoundationTag) ||
            Actor->ActorHasTag(ArenaRailSouthTag) || Actor->ActorHasTag(ArenaRailNorthTag) ||
            Actor->ActorHasTag(ArenaRailWestTag) || Actor->ActorHasTag(ArenaRailEastTag);
        if (bIndustrialSurface && Industrial)
        {
            TArray<UMeshComponent *> Meshes;
            Actor->GetComponents<UMeshComponent>(Meshes);
            for (UMeshComponent *Mesh : Meshes)
            {
                for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
                {
                    // Reuse the material instance during replay resets.
                    UMaterialInstanceDynamic *Mat = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot));
                    if (!Mat || Mat->Parent != Industrial)
                    {
                        Mat = UMaterialInstanceDynamic::Create(Industrial, Mesh);
                        Mesh->SetMaterial(Slot, Mat);
                    }
                    Mat->SetVectorParameterValue(TEXT("BaseColor"), AWRetro::Steel * (Actor->ActorHasTag(ArenaGroundTag) ? 0.5f : 1.f));
                }
            }
        }
    }
}

void AAWArenaRenderer::SetSnapshot(const Automata::StepSnapshot &Snapshot)
{
    CombatEffects->SetSnapshot(Snapshot);
    ResolveTankActors();
    if (PlayerOneTank)
    {
        const FRotator BodyRotation = DirToRotation(Snapshot.robots[0].facing);
        PlayerOneTank->SetTargetTransform(
            GridToWorld(Snapshot.robots[0].x, Snapshot.robots[0].y),
            BodyRotation,
            FMath::FindDeltaAngleDegrees(BodyRotation.Yaw, DirToRotation(Snapshot.robots[0].cannonFacing).Yaw));
    }
    if (PlayerTwoTank)
    {
        const FRotator BodyRotation = DirToRotation(Snapshot.robots[1].facing);
        PlayerTwoTank->SetTargetTransform(
            GridToWorld(Snapshot.robots[1].x, Snapshot.robots[1].y),
            BodyRotation,
            FMath::FindDeltaAngleDegrees(BodyRotation.Yaw, DirToRotation(Snapshot.robots[1].cannonFacing).Yaw));
    }
    const int32 ActiveRobot = Snapshot.robots[0].currentCommand != INDEX_NONE
                                  ? 0
                              : Snapshot.robots[1].currentCommand != INDEX_NONE ? 1
                                                                                : INDEX_NONE;
    if (PlayerOneTank)
        PlayerOneTank->SetActiveIndicator(ActiveRobot == 0);
    if (PlayerTwoTank)
        PlayerTwoTank->SetActiveIndicator(ActiveRobot == 1);
    if (ActionPointItemSpawner)
        ActionPointItemSpawner->SetReplayStep(Snapshot.step);
}

void AAWArenaRenderer::ResetDamagePresentation()
{
    CombatEffects->ResetDamagePresentation(InitialRobotHealth);
    for (const TPair<int32, TObjectPtr<ATableObstable>> &Entry : Obstacles)
    {
        if (!Entry.Value)
            continue;
        const int32 Health = Entry.Key >= 0 &&
                                     static_cast<size_t>(Entry.Key) < InitialObstacleHealth.size()
                                 ? InitialObstacleHealth[static_cast<size_t>(Entry.Key)]
                                 : Entry.Value->GetMaxHealth();
        Entry.Value->SetHealth(Health);
    }
}

void AAWArenaRenderer::ResetDamagePresentation(const Automata::StepSnapshot &Snapshot)
{
    CombatEffects->ResetDamagePresentation(
        {Snapshot.robots[0].hp, Snapshot.robots[1].hp});
    for (const TPair<int32, TObjectPtr<ATableObstable>> &Entry : Obstacles)
        if (Entry.Value && Entry.Key >= 0 &&
            static_cast<size_t>(Entry.Key) < Snapshot.obstacleHealth.size())
            Entry.Value->SetHealth(Snapshot.obstacleHealth[static_cast<size_t>(Entry.Key)]);
}

int32 AAWArenaRenderer::GetPresentedRobotHealth(int32 RobotIndex) const
{
    return CombatEffects ? CombatEffects->GetPresentedRobotHealth(RobotIndex) : 0;
}

void AAWArenaRenderer::ProcessEvents(const TArray<Automata::SimEvent> &Events, int32 FromStep, int32 ToStep)
{
    CombatEffects->ProcessEvents(Events, FromStep, ToStep);
}

void AAWArenaRenderer::ResetVisuals()
{
    ResetDamagePresentation();
    ResolveTankActors();
    if (PlayerOneTank)
        PlayerOneTank->ResetVisual();
    if (PlayerTwoTank)
        PlayerTwoTank->ResetVisual();
    if (ActionPointItemSpawner)
        ActionPointItemSpawner->SetReplayStep(INDEX_NONE);
}

void AAWArenaRenderer::UpdatePlanProjection(int32 RobotIndex, const Automata::RobotState &InitialRobot,
                                            const TArray<Automata::StepSnapshot> &Snapshots,
                                            const TArray<Automata::SimEvent> &Events, int32 AnimatedStep)
{
    PlanProjection->UpdateProjection(RobotIndex, InitialRobot, Snapshots, Events, AnimatedStep);
}

void AAWArenaRenderer::SetPlanProjectionVisible(int32 RobotIndex, bool bVisible)
{
    PlanProjection->SetProjectionVisible(RobotIndex, bVisible);
}

void AAWArenaRenderer::ClearPlanProjection(int32 RobotIndex)
{
    PlanProjection->ClearProjection(RobotIndex);
}

void AAWArenaRenderer::ClearAllPlanProjections()
{
    PlanProjection->ClearAllProjections();
}

void AAWArenaRenderer::BuildFloorGrid(int32 Width, int32 Height)
{
    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FColor> Colors;

    const float CellSize = AWVisualConfig::CellSize;
    const float Gap = AWVisualConfig::GridGap;

    for (int32 Y = 0; Y < Height; ++Y)
    {
        for (int32 X = 0; X < Width; ++X)
        {
            int32 BaseIdx = Vertices.Num();
            float X0 = X * CellSize;
            float Y0 = Y * CellSize;

            Vertices.Add(FVector(X0 + Gap, Y0 + Gap, AWVisualConfig::FloorZ));
            Vertices.Add(FVector(X0 + CellSize - Gap, Y0 + Gap, AWVisualConfig::FloorZ));
            Vertices.Add(FVector(X0 + CellSize - Gap, Y0 + CellSize - Gap, AWVisualConfig::FloorZ));
            Vertices.Add(FVector(X0 + Gap, Y0 + CellSize - Gap, AWVisualConfig::FloorZ));

            Triangles.Add(BaseIdx);
            Triangles.Add(BaseIdx + 1);
            Triangles.Add(BaseIdx + 2);
            Triangles.Add(BaseIdx);
            Triangles.Add(BaseIdx + 2);
            Triangles.Add(BaseIdx + 3);

            for (int32 i = 0; i < 4; ++i)
                Normals.Add(FVector::UpVector);
            UVs.Add(FVector2D(0, 0));
            UVs.Add(FVector2D(1, 0));
            UVs.Add(FVector2D(1, 1));
            UVs.Add(FVector2D(0, 1));

            // Checkerboard pattern: dark neutral with luminous grid lines
            bool bDark = ((X + Y) % 2 == 0);
            FColor CellColor = bDark ? FColor(1, 2, 3) : FColor(2, 3, 4);
            for (int32 i = 0; i < 4; ++i)
                Colors.Add(CellColor);
        }
    }

    FloorMesh->CreateMeshSection(0, Vertices, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
    UMaterialInterface *ArenaMaterial = LoadObject<UMaterialInterface>(nullptr, AWVisualAssets::M_RetroDeck);
    if (!ArenaMaterial)
        ArenaMaterial = LoadObject<UMaterialInterface>(nullptr, AWVisualAssets::M_ArenaCell);
    if (ArenaMaterial)
        FloorMesh->SetMaterial(0, ArenaMaterial);
}

void AAWArenaRenderer::BuildRetroGrid(int32 Width, int32 Height)
{
    RetroGrid->ClearAllMeshSections();
    const float Cell = AWVisualConfig::CellSize;
    const float W = Width * Cell, H = Height * Cell;
    const float Z = AWVisualConfig::FloorZ + 0.7f;
    AWRetro::FPanels Grid, Edge, Markers, Deck;
    for (int32 X = 0; X <= Width; ++X)
    {
        const float P = X * Cell;
        const float Half = X % 5 == 0 ? 1.35f : 0.65f;
        Grid.Rect(P-Half, 0.f, P+Half, H, Z);
    }
    for (int32 Y = 0; Y <= Height; ++Y)
    {
        const float P = Y * Cell;
        const float Half = Y % 5 == 0 ? 1.35f : 0.65f;
        Grid.Rect(0.f, P-Half, W, P+Half, Z);
    }
    // Double outer rail with restrained amber telemetry ticks at each cell.
    Edge.Rect(-9.f, -9.f, W+9.f, -6.f, Z);
    Edge.Rect(-9.f, H+6.f, W+9.f, H+9.f, Z);
    Edge.Rect(-9.f, -6.f, -6.f, H+6.f, Z);
    Edge.Rect(W+6.f, -6.f, W+9.f, H+6.f, Z);
    for (int32 X = 0; X < Width; ++X)
    {
        const float P = (X + 0.5f) * Cell;
        const float Len = X % 5 == 0 ? 20.f : 10.f;
        Edge.Rect(P-1.7f, -9.f-Len, P+1.7f, -9.f, Z);
        Edge.Rect(P-1.7f, H+9.f, P+1.7f, H+9.f+Len, Z);
    }
    for (int32 Y = 0; Y < Height; ++Y)
    {
        const float P = (Y + 0.5f) * Cell;
        Edge.Rect(-22.f, P-1.5f, -9.f, P+1.5f, Z);
        Edge.Rect(W+9.f, P-1.5f, W+22.f, P+1.5f, Z);
    }
    for (const float X : {0.f, W})
        for (const float Y : {0.f, H})
            Markers.Rect(X-5.f, Y-5.f, X+5.f, Y+5.f, Z+0.15f);
    // Industrial deck panels outside the playable cells. Use blank channels between panels.
    for (int32 X = 0; X < Width; ++X)
    {
        const float P = X*Cell;
        Deck.Rect(P+5.f,-42.f,P+Cell-5.f,-30.f,Z);
        Deck.Rect(P+5.f,H+30.f,P+Cell-5.f,H+42.f,Z);
    }
    for (int32 Y = 0; Y < Height; ++Y)
    {
        const float P = Y*Cell;
        Deck.Rect(-42.f,P+5.f,-30.f,P+Cell-5.f,Z);
        Deck.Rect(W+30.f,P+5.f,W+42.f,P+Cell-5.f,Z);
    }
    Grid.Apply(RetroGrid, 0, AWRetro::Phosphor, 0.38f, 0.75f);
    Edge.Apply(RetroGrid, 1, AWRetro::Amber, 1.25f);
    Markers.Apply(RetroGrid, 2, AWRetro::Magenta, 1.5f);
    Deck.Apply(RetroGrid, 3, AWRetro::Cyan, 0.16f, 0.8f);
}

void AAWArenaRenderer::SpawnCoverVisuals(int32 Width, int32 Height, const TArray<Automata::CellType> &Grid)
{
    for (const TPair<int32, TObjectPtr<ATableObstable>> &Entry : Obstacles)
        if (Entry.Value)
            Entry.Value->Destroy();
    Obstacles.Reset();

    if (!ObstacleClass)
        return;

    // CoverIdx drives deterministic color and silhouette variation.
    int32 CoverIdx = 0;
    for (int32 Y = 0; Y < Height; ++Y)
    {
        for (int32 X = 0; X < Width; ++X)
        {
            int32 CellIdx = Y * Width + X;
            if (CellIdx >= Grid.Num())
                break;

            if (Grid[CellIdx] == Automata::CellType::Cover)
            {
                FVector Pos = GridToWorld(X, Y);
                Pos.Z = AWVisualConfig::FloorZ;

                // Cycle through four tones so adjacent obstacles remain distinct.
                FLinearColor CoverColor;
                switch (CoverIdx % 4)
                {
                case 0:
                    CoverColor = FLinearColor(0.15f, 0.085f, 0.035f);
                    break;
                case 1:
                    CoverColor = FLinearColor(0.035f, 0.13f, 0.15f);
                    break;
                case 2:
                    CoverColor = FLinearColor(0.12f, 0.045f, 0.10f);
                    break;
                default:
                    CoverColor = FLinearColor(0.045f, 0.115f, 0.075f);
                    break;
                }

                FActorSpawnParameters SpawnParameters;
                SpawnParameters.Owner = this;
                SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                if (ATableObstable *Obstacle = GetWorld()->SpawnActor<ATableObstable>(ObstacleClass, Pos, FRotator::ZeroRotator, SpawnParameters))
                {
                    Obstacle->InitializeObstacle(CellIdx, CoverColor, CoverIdx);
                    Obstacles.Add(CellIdx, Obstacle);
                }

                ++CoverIdx;
            }
        }
    }
}

void AAWArenaRenderer::TriggerMuzzleFlash(AAWTankActor *Tank)
{
    CombatEffects->TriggerMuzzleFlash(Tank);
}

void AAWArenaRenderer::SetFinalEffects(const std::array<FAWRobotEffects, 2> &FinalEffects)
{
    CombatEffects->SetFinalEffects(FinalEffects);
}

FVector AAWArenaRenderer::GridToWorld(int32 X, int32 Y) const
{
    return FVector(
        X * AWVisualConfig::CellSize + AWVisualConfig::CellSize * 0.5f,
        Y * AWVisualConfig::CellSize + AWVisualConfig::CellSize * 0.5f,
        AWVisualConfig::RobotZ);
}

FRotator AAWArenaRenderer::DirToRotation(Automata::Dir D) const
{
    switch (D)
    {
    case Automata::Dir::North:
        return FRotator(0, -90, 0);
    case Automata::Dir::East:
        return FRotator(0, 0, 0);
    case Automata::Dir::South:
        return FRotator(0, 90, 0);
    case Automata::Dir::West:
        return FRotator(0, 180, 0);
    default:
        return FRotator::ZeroRotator;
    }
}

void AAWArenaRenderer::ResolveTankActors()
{
    if (PlayerOneTank && PlayerTwoTank)
        return;

    for (TActorIterator<AAWTankActor> It(GetWorld()); It; ++It)
    {
        AAWTankActor *Tank = *It;
        if (Tank->IsPlanProjection())
            continue;
        if (Tank->GetRobotIndex() == 0 && !PlayerOneTank)
            PlayerOneTank = Tank;
        else if (Tank->GetRobotIndex() == 1 && !PlayerTwoTank)
            PlayerTwoTank = Tank;
    }
}

void AAWArenaRenderer::ResolveActionPointItemSpawner()
{
    if (ActionPointItemSpawner)
        return;

    for (TActorIterator<AAWAPItemSpawner> It(GetWorld()); It; ++It)
    {
        ActionPointItemSpawner = *It;
        return;
    }

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.Owner = this;
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ActionPointItemSpawner = GetWorld()->SpawnActor<AAWAPItemSpawner>(
        AAWAPItemSpawner::StaticClass(), GetActorTransform(), SpawnParameters);
}
