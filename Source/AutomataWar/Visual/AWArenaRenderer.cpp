/**
 * @file AWArenaRenderer.cpp
 * @brief Implementation of the presentation-only arena renderer.
 */

#include "AWArenaRenderer.h"
#include "AWArenaSceneryComponent.h"
#include "AWExtractionPresentationComponent.h"
#include "AWRecoveryPresentationComponent.h"
#include "AWAPItemSpawner.h"
#include "AWCombatEffectsComponent.h"
#include "AWIsometricCamera.h"
#include "AWPlanProjectionComponent.h"
#include "AWTankActor.h"
#include "AWVisualTypes.h"
#include "AWRetroStyle.h"
#include "Components/MeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "TableObstacle.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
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
    const FName ThemeSceneTag(TEXT("AWThemeScene"));
    const FName PolygonGroundTag(TEXT("AWPolygonGround"));
    FName SceneThemeTag(EAWArenaTheme Theme)
    {
        switch (Theme)
        {
        case EAWArenaTheme::Holographic: return TEXT("AWScene_Holographic");
        case EAWArenaTheme::Arcade: return TEXT("AWScene_Arcade");
        default: return TEXT("AWScene_Industrial");
        }
    }
    float ReadAnchor(const AActor* Actor, const TCHAR* Prefix, float Default)
    {
        for (const FName& Tag : Actor->Tags)
        {
            const FString Value = Tag.ToString();
            if (Value.StartsWith(Prefix))
                return FCString::Atof(*Value.Mid(FCString::Strlen(Prefix)));
        }
        return Default;
    }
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
    Scenery = CreateDefaultSubobject<UAWArenaSceneryComponent>(TEXT("Scenery"));
    ExtractionPresentation = CreateDefaultSubobject<UAWExtractionPresentationComponent>(TEXT("ExtractionPresentation"));
    RecoveryPresentation = CreateDefaultSubobject<UAWRecoveryPresentationComponent>(TEXT("RecoveryPresentation"));

    ObstacleClass = ATableObstacle::StaticClass();
}

void AAWArenaRenderer::BeginPlay()
{
    Super::BeginPlay();
    ResolveTankActors();
    ResolveActionPointItemSpawner();
}

void AAWArenaRenderer::InitializeArena(const Automata::SimConfig &Config,
                                       const TArray<Automata::CellType> &Grid,
                                       const TArray<Automata::SimEvent> &Events, EAWArenaTheme Theme)
{
    ClearExtraction();
    ActiveTheme = Theme;
    ActiveStyle = UAWArenaThemeAsset::DefaultStyle(Theme);
    ActiveArt = UAWArenaThemeAsset::LoadTheme(Theme);
    if (const TObjectPtr<UAWArenaThemeAsset> *Override = ThemeOverrides.Find(Theme))
        if (*Override)
            ActiveArt = *Override;
    if (ActiveArt)
        ActiveStyle = ActiveArt->Style;
    RetroFog->SetFogInscatteringColor(ActiveStyle.Fog);
    RetroFog->SetFogMaxOpacity(Theme == EAWArenaTheme::Holographic ? 0.025f : 0.05f);
    ClearAllPlanProjections();
    ArenaGridWidth = Config.gridWidth;
    InitialObstacleHealth = Config.initialState.obstacleHealth;
    InitialRobotHealth = Config.initialState.robotHP;
    ResizeArenaPresentation(Config.gridWidth, Config.gridHeight);
    // Scenery must be generated after the selected terrain has been fitted to the board.
    const UStaticMeshComponent* Ground = nullptr;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        if (It->ActorHasTag(PolygonGroundTag) && It->ActorHasTag(SceneThemeTag(ActiveTheme)))
        {
            Ground = It->FindComponentByClass<UStaticMeshComponent>();
            break;
        }
    if (Scenery)
        Scenery->Rebuild(Config.gridWidth, Config.gridHeight, Config.seed, ActiveTheme, ActiveArt, Ground);
    BuildFloorGrid(Config.gridWidth, Config.gridHeight);
    BuildRetroGrid(Config.gridWidth, Config.gridHeight);
    SpawnCoverVisuals(Config.gridWidth, Config.gridHeight, Grid);
    ResetDamagePresentation();
    if (ExtractionPresentation && Config.rules.Type == EAWMatchRuleType::Evacuation &&
        Config.rules.ExtractionX >= 0 && Config.rules.ExtractionY >= 0)
        ExtractionPresentation->Configure(GridToWorld(Config.rules.ExtractionX, Config.rules.ExtractionY),
            ActiveStyle.Accent, FMath::Max(1800.f, FMath::Max(Config.gridWidth, Config.gridHeight) * AWVisualConfig::CellSize * 1.6f));
    if (RecoveryPresentation && Config.rules.Type == EAWMatchRuleType::Recovery &&
        Config.rules.ExtractionX >= 0 && Config.rules.ExtractionY >= 0)
        RecoveryPresentation->Configure(GridToWorld(Config.rules.ExtractionX, Config.rules.ExtractionY),
            ActiveStyle.Accent, Config.rules.ExtractionX, Config.rules.ExtractionY);
    for (TActorIterator<AAWIsometricCamera> It(GetWorld()); It; ++It)
    {
        It->FrameArena(Config.gridWidth, Config.gridHeight, AWVisualConfig::CellSize);
        It->ConfigureArenaFilter(ActiveArt ? ActiveArt->CRT : FAWArenaCRTSettings{});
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
    UMaterialInterface *Industrial = LoadObject<UMaterialInterface>(nullptr, AWVisualAssets::M_ArenaThemeDeck);
    if (!Industrial) Industrial = LoadObject<UMaterialInterface>(nullptr, AWVisualAssets::M_Robot);

    bool bHasPolygonGround = false;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        if (It->ActorHasTag(PolygonGroundTag) && It->ActorHasTag(SceneThemeTag(ActiveTheme)))
        {
            bHasPolygonGround = true;
            break;
        }

    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        AActor *Actor = *It;
        FVector Location = Actor->GetActorLocation();
        FVector Scale = Actor->GetActorScale3D();

        // The textured perimeter modules replace the legacy solid rails.
        if (Actor->ActorHasTag(ArenaRailSouthTag) || Actor->ActorHasTag(ArenaRailNorthTag) || Actor->ActorHasTag(ArenaRailWestTag) || Actor->ActorHasTag(ArenaRailEastTag))
            Actor->SetActorHiddenInGame(ActiveArt && ActiveArt->DeckMaterial);

        if (Actor->ActorHasTag(PolygonGroundTag))
        {
            const bool bActive = Actor->ActorHasTag(SceneThemeTag(ActiveTheme));
            Actor->SetActorHiddenInGame(!bActive);
            Actor->SetActorEnableCollision(false);
            const FTransform& Original = AuthoredDressingTransforms.FindOrAdd(Actor, Actor->GetActorTransform());
            const FVector AuthoredScale = Original.GetScale3D();
            // Preserve the level basin under the board and scenery; slopes live outside it.
            const float TerrainRatioX = (Width + 5.f) / (Automata::DefaultGridWidth + 5.f);
            const float TerrainRatioY = (Height + 5.f) / (Automata::DefaultGridHeight + 5.f);
            Actor->SetActorLocation(ArenaCenter + FVector(0.f,0.f,Original.GetLocation().Z - ArenaOrigin.Z));
            Actor->SetActorScale3D(FVector(AuthoredScale.X * TerrainRatioX, AuthoredScale.Y * TerrainRatioY,
                AuthoredScale.Z * FMath::Clamp(FMath::Max(TerrainRatioX,TerrainRatioY),0.75f,1.6f)));
            continue;
        }
        if (Actor->ActorHasTag(ArenaGroundTag))
        {
            Actor->SetActorHiddenInGame(bHasPolygonGround);
            Actor->SetActorLocation(FVector(ArenaCenter.X, ArenaCenter.Y, Location.Z));
            // Extend the non-playable background past the square perspective frustum.
            const float BackgroundSpan = FMath::Max(Width, Height) * 4.f;
            Actor->SetActorScale3D(FVector(BackgroundSpan, BackgroundSpan, Scale.Z));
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
        else if (Actor->ActorHasTag(ThemeSceneTag))
        {
            // Editor-authored scenery is exclusive to the selected theme. Each
            // group retains its exact dimensions and its authored edge clearance.
            Actor->SetActorHiddenInGame(!Actor->ActorHasTag(SceneThemeTag(ActiveTheme)));
            Actor->SetActorEnableCollision(false);
            const FTransform& Original = AuthoredDressingTransforms.FindOrAdd(Actor, Actor->GetActorTransform());
            const FVector Local = Original.GetLocation() - ArenaOrigin;
            const float AnchorX = ReadAnchor(Actor, TEXT("AWAnchorX="), Local.X);
            const float AnchorY = ReadAnchor(Actor, TEXT("AWAnchorY="), Local.Y);
            const float NewX = UAWArenaThemeAsset::RemapSceneAnchor(AnchorX, Automata::DefaultGridWidth * CellSize, Width * CellSize);
            const float NewY = UAWArenaThemeAsset::RemapSceneAnchor(AnchorY, Automata::DefaultGridHeight * CellSize, Height * CellSize);
            Actor->SetActorLocation(ArenaOrigin + Local + FVector(NewX - AnchorX, NewY - AnchorY, 0.f));
            // Structural shell spans have fixed clearance at both ends; only
            // their long axis adapts. Other scene props keep the authored size.
            FVector SceneScale = Original.GetScale3D();
            if (Actor->ActorHasTag(TEXT("AWSceneSpanX"))) SceneScale.X *= (Width * CellSize + 200.f) / (Automata::DefaultGridWidth * CellSize + 200.f);
            if (Actor->ActorHasTag(TEXT("AWSceneSpanY"))) SceneScale.Y *= (Height * CellSize + 200.f) / (Automata::DefaultGridHeight * CellSize + 200.f);
            Actor->SetActorScale3D(SceneScale);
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
                    Mat->SetVectorParameterValue(TEXT("BaseColor"), ActiveStyle.Surround * (Actor->ActorHasTag(ArenaGroundTag) ? 1.f : 0.65f));
                    Mat->SetVectorParameterValue(TEXT("EmissiveColor"),FLinearColor::Black);
                    Mat->SetScalarParameterValue(TEXT("Roughness"),0.96f);
                    Mat->SetScalarParameterValue(TEXT("Metallic"),0.0f);
                }
            }
        }
    }
}

void AAWArenaRenderer::SetSnapshot(const Automata::StepSnapshot &Snapshot)
{
    CombatEffects->SetSnapshot(Snapshot);
    if (RecoveryPresentation)
        RecoveryPresentation->SetCollected(Snapshot.robots[0].x, Snapshot.robots[0].y, Snapshot.robots[0].hp);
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
    for (const TPair<int32, TObjectPtr<ATableObstacle>> &Entry : Obstacles)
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
    for (const TPair<int32, TObjectPtr<ATableObstacle>> &Entry : Obstacles)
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

bool AAWArenaRenderer::BeginExtractionAnimation()
{
    ResolveTankActors();
    return ExtractionPresentation && ExtractionPresentation->BeginAbduction(PlayerOneTank);
}

bool AAWArenaRenderer::IsExtractionAnimating() const
{
    return ExtractionPresentation && ExtractionPresentation->IsAbducting();
}

void AAWArenaRenderer::ClearExtraction()
{
    if (ExtractionPresentation)
        ExtractionPresentation->Clear();
    if (RecoveryPresentation)
        RecoveryPresentation->Clear();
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
    FloorMesh->ClearAllMeshSections();
    const float Cell = AWVisualConfig::CellSize;
    AWRetro::FPanels Surface;
    // One continuous sheet: world-scale UVs instead of a 1x1 texture on every cell.
    Surface.Rect(0.f,0.f,Width*Cell,Height*Cell,AWVisualConfig::FloorZ+0.3f);
    for (int32 I=0; I<Surface.Vertices.Num(); ++I)
        Surface.UVs[I] = FVector2D(Surface.Vertices[I].X,Surface.Vertices[I].Y)/(4.f*Cell);
    for (int32 T=0; T<Surface.Triangles.Num(); T+=3)
        Swap(Surface.Triangles[T+1],Surface.Triangles[T+2]);
    FloorMesh->CreateMeshSection(0,Surface.Vertices,Surface.Triangles,Surface.Normals,Surface.UVs,Surface.Colors,TArray<FProcMeshTangent>(),false);
    if (ActiveArt && ActiveArt->FloorMaterialA)
        FloorMesh->SetMaterial(0,ActiveArt->FloorMaterialA);
    else if (UMaterialInterface* Deck = LoadObject<UMaterialInterface>(nullptr,AWVisualAssets::M_ArenaThemeDeck))
    {
        UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Deck,FloorMesh);
        Mat->SetVectorParameterValue(TEXT("BaseColor"),ActiveStyle.FloorA);
        Mat->SetVectorParameterValue(TEXT("EmissiveColor"),FLinearColor::Black);
        Mat->SetScalarParameterValue(TEXT("Roughness"),0.94f);
        Mat->SetScalarParameterValue(TEXT("Metallic"),0.f);
        FloorMesh->SetMaterial(0,Mat);
    }
}

void AAWArenaRenderer::BuildRetroGrid(int32 Width, int32 Height)
{
    RetroGrid->ClearAllMeshSections();
    const float Cell = AWVisualConfig::CellSize;
    const float W=Width*Cell,H=Height*Cell,Z=AWVisualConfig::FloorZ+0.72f;
    const float Margin = 1.25f*Cell;
    AWRetro::FPanels Grid, Edge, Corners, Deck;
    // A uniform hairline grid, with no alternating tile fill, gaps, or major lines.
    const float Half = ActiveStyle.GridHalfWidth;
    for (int32 X=1;X<Width;++X) Grid.Rect(X*Cell-Half,0.f,X*Cell+Half,H,Z);
    for (int32 Y=1;Y<Height;++Y) Grid.Rect(0.f,Y*Cell-Half,W,Y*Cell+Half,Z);
    // One restrained inset outline and short corner registration marks.
    Edge.Rect(-1.2f,-1.2f,W+1.2f,0.f,Z);
    Edge.Rect(-1.2f,H,W+1.2f,H+1.2f,Z);
    Edge.Rect(-1.2f,0.f,0.f,H,Z);
    Edge.Rect(W,0.f,W+1.2f,H,Z);
    for (const float X : {0.f,W})
        for (const float Y : {0.f,H})
        {
            const float SX=X==0.f?-1.f:1.f, SY=Y==0.f?-1.f:1.f;
            const float X2=X+SX*16.f,Y2=Y+SY*16.f;
            Corners.Rect(FMath::Min(X,X2),Y-1.8f,FMath::Max(X,X2),Y+1.8f,Z+0.1f);
            Corners.Rect(X-1.8f,FMath::Min(Y,Y2),X+1.8f,FMath::Max(Y,Y2),Z+0.1f);
        }
    const float DZ=AWVisualConfig::FloorZ+0.4f;
    Deck.Rect(-Margin,-Margin,W+Margin,0.f,DZ);
    Deck.Rect(-Margin,H,W+Margin,H+Margin,DZ);
    Deck.Rect(-Margin,0.f,0.f,H,DZ);
    Deck.Rect(W,0.f,W+Margin,H,DZ);
    for(int32 I=0;I<Deck.Vertices.Num();++I)
        Deck.UVs[I]=FVector2D(Deck.Vertices[I].X,Deck.Vertices[I].Y)/(4.f*Cell);
    Grid.Apply(RetroGrid,0,ActiveStyle.Grid,ActiveStyle.GridIntensity,0.48f);
    Edge.Apply(RetroGrid,1,ActiveStyle.Border,ActiveStyle.BorderIntensity*0.22f,0.65f);
    Corners.Apply(RetroGrid,2,ActiveStyle.Accent,ActiveStyle.BorderIntensity*0.34f,0.85f);
    auto ApplyArt=[this](AWRetro::FPanels& P,int32 Section,UMaterialInterface* Material)
    {
        if(!Material||P.Vertices.IsEmpty()) return;
        for(int32 T=0;T<P.Triangles.Num();T+=3) Swap(P.Triangles[T+1],P.Triangles[T+2]);
        RetroGrid->CreateMeshSection(Section,P.Vertices,P.Triangles,P.Normals,P.UVs,P.Colors,TArray<FProcMeshTangent>(),false);
        RetroGrid->SetMaterial(Section,Material);
    };
    if(ActiveArt && ActiveArt->DeckMaterial)
        ApplyArt(Deck,3,ActiveArt->DeckMaterial);
    else
        Deck.Apply(RetroGrid,3,ActiveStyle.Surround,0.16f,0.8f);

    // Small fixed scenery clusters. Mesh sections are grouped by sprite material;
    // they are non-colliding, never inside a playable square and never in sim state.
    if(ActiveArt && ActiveArt->bShowPerimeterDressing && !ActiveArt->DressingMaterials.IsEmpty())
    {
        const int32 N=ActiveArt->DressingMaterials.Num();
        TArray<AWRetro::FPanels> Props;
        Props.SetNum(N);
        const TArray<FBox2D> Bounds=UAWArenaThemeAsset::DressingBounds(Width,Height);
        for(int32 I=0;I<Bounds.Num();++I)
        {
            const FBox2D& B=Bounds[I];
            AWRetro::FPanels& P=Props[I%N];
            const int32 V=P.UVs.Num();
            P.Rect(B.Min.X*Cell,B.Min.Y*Cell,B.Max.X*Cell,B.Max.Y*Cell,Z+0.3f);
            // Camera looks along -Z with screen right along +Y.
            P.UVs[V]=FVector2D(0,1); P.UVs[V+1]=FVector2D(0,0);
            P.UVs[V+2]=FVector2D(1,0); P.UVs[V+3]=FVector2D(1,1);
        }
        for(int32 I=0;I<N;++I)
            ApplyArt(Props[I],4+I,ActiveArt->DressingMaterials[I]);
    }
}

void AAWArenaRenderer::SpawnCoverVisuals(int32 Width, int32 Height, const TArray<Automata::CellType> &Grid)
{
    for (const TPair<int32, TObjectPtr<ATableObstacle>> &Entry : Obstacles)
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

                const float Variant = 0.78f + (CoverIdx%4)*0.15f;
                const FLinearColor CoverColor = ActiveStyle.Cover * Variant;

                FActorSpawnParameters SpawnParameters;
                SpawnParameters.Owner = this;
                SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                if (ATableObstacle *Obstacle = GetWorld()->SpawnActor<ATableObstacle>(ObstacleClass, Pos, FRotator::ZeroRotator, SpawnParameters))
                {
                    Obstacle->InitializeObstacle(CellIdx, CoverColor, CoverIdx, ActiveTheme, ActiveStyle.Border, ActiveStyle.Accent, ActiveArt ? ActiveArt->CoverMeshForVariant(CoverIdx) : nullptr, ActiveArt ? ActiveArt->CoverMaterial.Get() : nullptr);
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
