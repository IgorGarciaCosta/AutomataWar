/**
 * @file AWPresentationTests.cpp
 * @brief Focused replay-navigation and HUD contract tests.
 */

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "AutomataWar/Core/Replay/AWReplayController.h"
#include "AutomataWar/UI/AWHUDWidget.h"
#include "AutomataWar/UI/AWUITypes.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "AutomataWar/UI/AWScreenWidget.h"
#include "AutomataWar/UI/AWTypewriterTextBlock.h"
#include "AutomataWar/Visual/AWPlanVisualizationSubsystem.h"
#include "AutomataWar/Visual/AWVisualTypes.h"
#include "AutomataWar/Visual/AWRetroStyle.h"
#include "AutomataWar/Visual/AWArenaTheme.h"
#include "AutomataWar/Visual/AWArenaSceneryComponent.h"
#include "AutomataWar/Visual/AWIsometricCamera.h"
#include "Materials/Material.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "UObject/MetaData.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetroUITheme, "AutomataWar.UI.Theme.FontsAndContrast",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRetroUITheme::RunTest(const FString &Parameters)
{
    TestTrue(TEXT("Display typeface staged"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / AWUIAssets::DisplayFontFile)));
    TestTrue(TEXT("Telemetry typeface staged"), IFileManager::Get().FileExists(*(FPaths::ProjectContentDir() / AWUIAssets::MonoFontFile)));
    const auto Contrast = [](const FLinearColor &Light, const FLinearColor &Dark)
    {
        return (Light.GetLuminance() + 0.05f) / (Dark.GetLuminance() + 0.05f);
    };
    TestTrue(TEXT("Main text contrast exceeds 4.5:1"), Contrast(AWUIColors::TextPrimary, AWUIColors::Panel) >= 4.5f);
    TestTrue(TEXT("Cyan team text contrast exceeds 4.5:1"), Contrast(AWUIColors::PlayerAccent(0), AWUIColors::Panel) >= 4.5f);
    TestTrue(TEXT("Amber team text contrast exceeds 4.5:1"), Contrast(AWUIColors::PlayerAccent(1), AWUIColors::Panel) >= 4.5f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaThemeChoice, "AutomataWar.Visual.ArenaTheme.IndependentPresets",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArenaThemeChoice::RunTest(const FString &Parameters)
{
    const auto Industrial = UAWArenaThemeAsset::DefaultStyle(EAWArenaTheme::Industrial);
    const auto Holographic = UAWArenaThemeAsset::DefaultStyle(EAWArenaTheme::Holographic);
    const auto Arcade = UAWArenaThemeAsset::DefaultStyle(EAWArenaTheme::Arcade);
    TestFalse(TEXT("Industrial and holographic floor palettes differ"), Industrial.FloorA.Equals(Holographic.FloorA));
    TestFalse(TEXT("Arcade and holographic border palettes differ"), Arcade.Border.Equals(Holographic.Border));
    TestEqual(TEXT("Standard grid is still 16 x 16"), GetArenaGridSize(EAWArenaSize::Standard), FIntPoint(16,16));
    FAWResolvedRound Round;
    Round.ArenaTheme = EAWArenaTheme::Arcade;
    TestEqual(TEXT("Replay conversion preserves chosen theme"), MakeResolvedRound(MakeReplayData(Round)).ArenaTheme,EAWArenaTheme::Arcade);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaAuthoredKits, "AutomataWar.Visual.ArenaTheme.AuthoredKits",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArenaAuthoredKits::RunTest(const FString& Parameters)
{
    TSet<const UObject*> FloorMaterials;
    for (const EAWArenaTheme Theme : {EAWArenaTheme::Industrial,EAWArenaTheme::Holographic,EAWArenaTheme::Arcade})
    {
        const UAWArenaThemeAsset* Art = UAWArenaThemeAsset::LoadTheme(Theme);
        if (!TestNotNull(TEXT("Theme data asset"),Art)) continue;
        TestNotNull(TEXT("Continuous floor"),Art->FloorMaterialA.Get());
        TestNotNull(TEXT("Perimeter material"),Art->DeckMaterial.Get());
        TestNotNull(TEXT("Preview floor"),Art->PreviewFloor.Get());
        TestNotNull(TEXT("Orbital cargo crate"),Art->CoverMesh.Get());
        TestNotNull(TEXT("Orbital safety barricade"),Art->CoverAlternateMesh.Get());
        TestNotNull(TEXT("Orbital vertex color material"),Art->CoverMaterial.Get());
        TestTrue(TEXT("Both cover types differ"),Art->CoverMesh != Art->CoverAlternateMesh);
        TestEqual(TEXT("Variant zero selects crate"),Art->CoverMeshForVariant(0),Art->CoverMesh.Get());
        TestEqual(TEXT("Variant one selects barricade"),Art->CoverMeshForVariant(1),Art->CoverAlternateMesh.Get());
        TestEqual(TEXT("Variant two selects rotated barricade"),Art->CoverMeshForVariant(2),Art->CoverAlternateMesh.Get());
        TestFalse(TEXT("Perimeter props disabled by default"),Art->bShowPerimeterDressing);
        TestTrue(TEXT("Multiple distinct perimeter props"),Art->DressingMaterials.Num() >= 3);
        for (const auto& Sprite : Art->DressingMaterials) TestNotNull(TEXT("Sprite material"),Sprite.Get());
        FloorMaterials.Add(Art->FloorMaterialA.Get());
    }
    TestEqual(TEXT("Three distinct floor materials"),FloorMaterials.Num(),3);
    for(int32 Size : {8,16,32})
    {
        const TArray<FBox2D> Bounds=UAWArenaThemeAsset::DressingBounds(Size,Size);
        TestTrue(TEXT("Decorations present"),Bounds.Num()>=8);
        for(const FBox2D& B:Bounds)
        {
            TestTrue(TEXT("No decoration enters playable squares"),B.Max.X<=0.f || B.Min.X>=Size || B.Max.Y<=0.f || B.Min.Y>=Size);
            TestTrue(TEXT("Decoration fits visible margin"),B.Min.X>=-1.25f&&B.Min.Y>=-1.25f&&B.Max.X<=Size+1.25f&&B.Max.Y<=Size+1.25f);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSceneAnchorRemapping, "AutomataWar.Visual.ArenaTheme.SceneAnchorRemapping",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSceneAnchorRemapping::RunTest(const FString& Parameters)
{
    for (float NewSpan : {800.f, 1600.f, 3200.f})
    {
        TestEqual(TEXT("Near edge clearance is preserved"), UAWArenaThemeAsset::RemapSceneAnchor(-165.f,1600.f,NewSpan), -165.f);
        TestEqual(TEXT("Far edge clearance is preserved"), UAWArenaThemeAsset::RemapSceneAnchor(1765.f,1600.f,NewSpan), NewSpan + 165.f);
        TestEqual(TEXT("Interior group anchors follow arena size"), UAWArenaThemeAsset::RemapSceneAnchor(800.f,1600.f,NewSpan), NewSpan * 0.5f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FObliqueCameraFraming, "AutomataWar.Visual.Camera.ObliqueFraming",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FObliqueCameraFraming::RunTest(const FString& Parameters)
{
    const float Cell = AWVisualConfig::CellSize;
    for (const bool bPerspective : {false, true})
    {
        double PreviousDistance = 0.0;
        float PreviousWidth = 0.f;
        for (const FIntPoint Grid : { GetArenaGridSize(EAWArenaSize::Compact),
                                      GetArenaGridSize(EAWArenaSize::Standard),
                                      GetArenaGridSize(EAWArenaSize::Expanded), FIntPoint(32, 8) })
        {
            FVector Location;
            FRotator Rotation;
            float Width;
            AAWIsometricCamera::CalculateArenaFrame(Grid.X, Grid.Y, Cell, bPerspective, Location, Rotation, Width);
            TestTrue(TEXT("Camera has requested oblique angle"), Rotation.Equals(FRotator(-60.f,0.f,0.f)));
            const FVector Center(Grid.X*Cell*0.5, Grid.Y*Cell*0.5, Cell*0.4);
            const FVector Forward = Rotation.Vector();
            const FVector Right = Rotation.RotateVector(FVector::RightVector);
            const FVector Up = Rotation.RotateVector(FVector::UpVector);
            if (bPerspective)
            {
                TestTrue(TEXT("Perspective camera frames the board slightly above its aim"),
                         FVector::DotProduct(Center-Location,Up) > 0.0);
                TestTrue(TEXT("Board center remains horizontally centered"),
                         FMath::Abs(FVector::DotProduct(Center-Location,Right)) < 0.001);
            }
            else
                TestTrue(TEXT("Camera aims at arena center"), (Center-Location).GetSafeNormal().Equals(Forward,0.0001));
            const FVector Extent(Grid.X*Cell*0.5 + AAWIsometricCamera::CameraMarginCells*Cell, Grid.Y*Cell*0.5 + AAWIsometricCamera::CameraMarginCells*Cell, Cell);
            for (const int32 X : {-1, 1})
                for (const int32 Y : {-1, 1})
                    for (const int32 Z : {-1, 1})
                    {
                        const FVector Offset = Center + FVector(Extent.X*X,Extent.Y*Y,Extent.Z*Z) - Location;
                        const double Depth = FVector::DotProduct(Offset,Forward);
                        const double HalfFrame = bPerspective ?
                            Depth * FMath::Tan(FMath::DegreesToRadians(AAWIsometricCamera::PerspectiveFOV * 0.5)) :
                            Width * 0.5;
                        TestTrue(TEXT("Full corner inside horizontal frame"),
                                 FMath::Abs(FVector::DotProduct(Offset,Right)) < HalfFrame);
                        TestTrue(TEXT("Full corner inside vertical frame"),
                                 FMath::Abs(FVector::DotProduct(Offset,Up)) < HalfFrame);
                        TestTrue(TEXT("Full corner in front of camera"), Depth > Cell);
                    }
            if (Grid.X == Grid.Y)
            {
                TestTrue(TEXT("Orthographic width increases with arena size"), Width > PreviousWidth);
                TestTrue(TEXT("Distance increases with arena size"), (Center-Location).Size() > PreviousDistance);
                PreviousWidth = Width;
                PreviousDistance = (Center-Location).Size();
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRetroPanelGeometry, "AutomataWar.Visual.Retro.PanelGeometry",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRetroPanelGeometry::RunTest(const FString &Parameters)
{
    AWRetro::FPanels Panels;
    Panels.Rect(0.f, 0.f, 12.f, 3.f, 2.f);
    Panels.Rect(15.f, 0.f, 20.f, 3.f, 2.f);
    TestEqual(TEXT("Two rectangles use eight vertices"), Panels.Vertices.Num(), 8);
    TestEqual(TEXT("Two rectangles use four triangles"), Panels.Triangles.Num(), 12);
    TestEqual(TEXT("Normals match vertices"), Panels.Normals.Num(), Panels.Vertices.Num());
    TestEqual(TEXT("UVs match vertices"), Panels.UVs.Num(), Panels.Vertices.Num());
    TestEqual(TEXT("Colors match vertices"), Panels.Colors.Num(), Panels.Vertices.Num());
    for (const int32 Index : Panels.Triangles)
        TestTrue(TEXT("Triangle index is valid"), Panels.Vertices.IsValidIndex(Index));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommandCount, "AutomataWar.UI.Commands.CountIsNine",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommandCount::RunTest(const FString &Parameters)
{
    TestEqual(TEXT("Exactly nine selectable commands"), static_cast<int32>(EAWCommand::Count), 9);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplayControllerSteps, "AutomataWar.UI.Replay.ControllerSteps",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FReplayControllerSteps::RunTest(const FString &Parameters)
{
    const TArray<EAWCommand> CommandsA = {
        EAWCommand::Move, EAWCommand::TurnLeft, EAWCommand::Move, EAWCommand::Fire};
    const TArray<EAWCommand> CommandsB = {EAWCommand::TurnRight, EAWCommand::Move};

    Automata::ReplayData Data;
    Data.seed = 12345;
    Data.commandsA = CommandsA;
    Data.commandsB = CommandsB;
    Automata::FAWReplayController Controller;
    TestTrue(TEXT("Controller initializes"), Controller.Initialize(Data));
    TestEqual(TEXT("Starts at first step"), Controller.GetCurrentStep(), 0);
    TestEqual(TEXT("Every queued command receives a replay step"), Controller.GetTotalSteps(), 6);
    Controller.StepForward();
    TestEqual(TEXT("Steps forward"), Controller.GetCurrentStep(), 1);
    Controller.SeekToStep(3);
    Controller.StepBackward();
    TestEqual(TEXT("Steps backward"), Controller.GetCurrentStep(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlanProjectionSteps, "AutomataWar.Visual.PlanProjection.StepsMatchQueue",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlanProjectionSteps::RunTest(const FString &Parameters)
{
    Automata::SimConfig Config;
    Config.gridWidth = 5;
    Config.gridHeight = 5;
    Config.initialState.gridWidth = Config.gridWidth;
    Config.initialState.gridHeight = Config.gridHeight;
    Config.initialState.grid.assign(25, Automata::CellType::Empty);
    Config.initialState.obstacleHealth.assign(25, 0);
    Config.initialState.actionPointItemValues.assign(25, 0);
    Config.initialState.robotX = {1, 3};
    Config.initialState.robotY = {1, 3};
    Config.initialState.robotFacing = {Automata::Dir::East, Automata::Dir::North};
    Config.initialState.robotCannonFacing = Config.initialState.robotFacing;

    const TArray<EAWCommand> Commands = {
        EAWCommand::Move, EAWCommand::TurnRight, EAWCommand::Move,
        EAWCommand::TurnCannonLeft, EAWCommand::Fire, EAWCommand::ChargeShield};
    Automata::RobotState InitialRobot;
    TArray<Automata::StepSnapshot> Snapshots;
    TArray<Automata::SimEvent> Events;

    TestTrue(TEXT("Projection builds from round-start state"),
             UAWPlanVisualizationSubsystem::BuildProjection(
                 0, Commands, Config, InitialRobot, Snapshots, Events));
    TestEqual(TEXT("Projection starts at the replicated tank X"), InitialRobot.x, 1);
    TestEqual(TEXT("Projection starts at the replicated tank Y"), InitialRobot.y, 1);
    TestEqual(TEXT("Every queued command receives a projection step"), Snapshots.Num(), Commands.Num());
    if (Snapshots.Num() == Commands.Num())
    {
        const Automata::RobotState &FinalRobot = Snapshots.Last().robots[0];
        TestEqual(TEXT("Projected movement reaches the expected X"), FinalRobot.x, 2);
        TestEqual(TEXT("Projected movement reaches the expected Y"), FinalRobot.y, 2);
        TestEqual(TEXT("Projected cannon turn leaves the chassis facing south"), FinalRobot.facing, Automata::Dir::South);
        TestEqual(TEXT("Projected cannon turn aims east"), FinalRobot.cannonFacing, Automata::Dir::East);
        TestTrue(TEXT("Projected charge is cosmetic state only"), FinalRobot.effects.bShieldCharged);
    }

    const TArray<EAWCommand> ShortenedCommands = {
        EAWCommand::Move, EAWCommand::TurnRight, EAWCommand::Move};
    TestTrue(TEXT("Projection rebuilds after removing commands"),
             UAWPlanVisualizationSubsystem::BuildProjection(
                 0, ShortenedCommands, Config, InitialRobot, Snapshots, Events));
    TestEqual(TEXT("Rollback removes projection steps"), Snapshots.Num(), ShortenedCommands.Num());
    TestFalse(TEXT("Rollback removes charged shield state"),
              Snapshots.IsEmpty() ? true : Snapshots.Last().robots[0].effects.bShieldCharged);
    TestFalse(TEXT("Rollback removes firing cosmetics"),
              Events.ContainsByPredicate([](const Automata::SimEvent &Event)
                                         { return Event.type == Automata::EventType::Fire; }));

    Config.startingRobot = 0;
    const TArray<EAWCommand> PlayerTwoCommands = {EAWCommand::TurnLeft, EAWCommand::Move};
    TestTrue(TEXT("Slot 2 projection builds when slot 1 owns initiative"),
             UAWPlanVisualizationSubsystem::BuildProjection(
                 1, PlayerTwoCommands, Config, InitialRobot, Snapshots, Events));
    TestEqual(TEXT("Empty opponent queue adds no projection steps"),
              Snapshots.Num(), PlayerTwoCommands.Num());
    TestFalse(TEXT("Every slot 2 snapshot belongs to slot 2"),
              Snapshots.ContainsByPredicate([](const Automata::StepSnapshot &Snapshot)
                                            { return Snapshot.robots[1].currentCommand == INDEX_NONE; }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHUDScreenCount, "AutomataWar.UI.HUD.ScreenCountIs6",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHUDScreenCount::RunTest(const FString &Parameters)
{
    TestEqual(TEXT("EAWScreen count"), static_cast<int32>(EAWScreen::LanguageReference) + 1, 6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTypewriterFrames, "AutomataWar.UI.Typewriter.Frames",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify title frames reveal characters while preserving the target's line layout. */
bool FTypewriterFrames::RunTest(const FString &Parameters)
{
    const FString Title = TEXT("AB\nC");
    TestEqual(TEXT("Initial frame"), UAWTypewriterTextBlock::FormatFrame(Title, 0, TEXT("|")),
              FString(TEXT("|  \n ")));
    TestEqual(TEXT("Mid-animation frame"), UAWTypewriterTextBlock::FormatFrame(Title, 2, TEXT("|")),
              FString(TEXT("AB|\n ")));
    TestEqual(TEXT("Completed frame"), UAWTypewriterTextBlock::FormatFrame(Title, Title.Len(), TEXT("|")),
              FString(TEXT("AB\nC|")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNextRoundAvailability, "AutomataWar.UI.Replay.NextRoundAvailability",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify Next Round is exposed only after both queues finish a non-terminal round. */
bool FNextRoundAvailability::RunTest(const FString &Parameters)
{
    const TArray<EAWCommand> Commands = {EAWCommand::Wait};
    FAWMatchOutcome Outcome;

    TestFalse(TEXT("Planning phase cannot advance"),
              CanAdvanceToNextRound(EAWMatchPhase::Programming, Outcome, Commands, Commands));
    TestFalse(TEXT("Replay without both revealed queues cannot advance"),
              CanAdvanceToNextRound(EAWMatchPhase::ReplayAutopsy, Outcome, Commands, {}));
    TestTrue(TEXT("Completed non-terminal replay can advance"),
             CanAdvanceToNextRound(EAWMatchPhase::ReplayAutopsy, Outcome, Commands, Commands));
    Outcome.bMatchEnded = true;
    TestFalse(TEXT("Terminal match cannot advance"),
              CanAdvanceToNextRound(EAWMatchPhase::ReplayAutopsy, Outcome, Commands, Commands));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMatchResultTiming, "AutomataWar.UI.MatchResult.AfterReplay",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify terminal results stay hidden until the completed round replay has finished. */
bool FMatchResultTiming::RunTest(const FString &Parameters)
{
    FAWMatchOutcome Outcome;
    Outcome.bMatchEnded = true;

    TestFalse(TEXT("Programming cannot reveal a result"),
              CanRevealMatchResult(EAWMatchPhase::Programming, Outcome, true));
    TestFalse(TEXT("Simulation cannot reveal a result"),
              CanRevealMatchResult(EAWMatchPhase::Simulation, Outcome, true));
    TestFalse(TEXT("Replay must finish before revealing a result"),
              CanRevealMatchResult(EAWMatchPhase::ReplayAutopsy, Outcome, false));
    TestTrue(TEXT("Completed terminal replay reveals its result"),
             CanRevealMatchResult(EAWMatchPhase::ReplayAutopsy, Outcome, true));
    Outcome.bMatchEnded = false;
    TestFalse(TEXT("Non-terminal replay has no result popup"),
              CanRevealMatchResult(EAWMatchPhase::ReplayAutopsy, Outcome, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMatchResultLabels, "AutomataWar.UI.MatchResult.Labels",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify the Content-authored messages for every result reason and viewpoint. */
bool FMatchResultLabels::RunTest(const FString &Parameters)
{
    const UEnum *MessageEnum = LoadObject<UEnum>(nullptr,
                                                 TEXT("/Game/UI/Data/E_MatchResultMessage.E_MatchResultMessage"));
    TestNotNull(TEXT("Match result message enum exists in Content"), MessageEnum);
    if (!MessageEnum)
        return false;

    TestEqual(TEXT("Enum owns exactly five messages"), MessageEnum->NumEnums() - 1, 5);
    TestEqual(TEXT("Solo HP win"), UAWMatchResultPopupWidget::FormatResultText(0, 0, EAWMatchEndReason::Health, false, MessageEnum).ToString(),
              FString(TEXT("You crushed your opponent")));
    TestEqual(TEXT("Solo AP win"), UAWMatchResultPopupWidget::FormatResultText(0, 0, EAWMatchEndReason::ActionPoints, false, MessageEnum).ToString(),
              FString(TEXT("That loser get no munny")));
    TestEqual(TEXT("Solo HP loss"), UAWMatchResultPopupWidget::FormatResultText(1, 0, EAWMatchEndReason::Health, false, MessageEnum).ToString(),
              FString(TEXT("Wasted, crushed, massacred")));
    TestEqual(TEXT("Solo AP loss"), UAWMatchResultPopupWidget::FormatResultText(1, 0, EAWMatchEndReason::ActionPoints, false, MessageEnum).ToString(),
              FString(TEXT("No more moves for you, bro")));
    TestEqual(TEXT("Local P1 viewpoint"), UAWMatchResultPopupWidget::FormatResultText(0, 0, EAWMatchEndReason::Health, true, MessageEnum).ToString(),
              FString(TEXT("P1: You crushed your opponent")));
    TestEqual(TEXT("Local P2 viewpoint"), UAWMatchResultPopupWidget::FormatResultText(0, 1, EAWMatchEndReason::Health, true, MessageEnum).ToString(),
              FString(TEXT("P2: Wasted, crushed, massacred")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVFXAssetContract, "AutomataWar.Visual.VFX.AssetContract",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify production VFX assets, finite effects, and required material usage flags. */
bool FVFXAssetContract::RunTest(const FString &Parameters)
{
    UNiagaraSystem *Muzzle = LoadObject<UNiagaraSystem>(nullptr, AWVisualAssets::NS_MuzzleFlash);
    UNiagaraSystem *Impact = LoadObject<UNiagaraSystem>(nullptr, AWVisualAssets::NS_Impact);
    UNiagaraSystem *Pickup = LoadObject<UNiagaraSystem>(nullptr, AWVisualAssets::NS_PickupEffect);
    UMaterial *EffectMaterial = LoadObject<UMaterial>(nullptr, AWVisualAssets::M_Effect);
    UMaterial *ShieldMaterial = LoadObject<UMaterial>(nullptr, AWVisualAssets::M_ShieldEnergy);
    UMaterial *PickupMaterial = LoadObject<UMaterial>(nullptr, AWVisualAssets::M_PickupEffect);
    TestNotNull(TEXT("Muzzle system exists"), Muzzle);
    TestNotNull(TEXT("Impact system exists"), Impact);
    TestNotNull(TEXT("Pickup system exists"), Pickup);
    TestNotNull(TEXT("Plan hologram material exists"), EffectMaterial);
    TestNotNull(TEXT("Shield energy material exists"), ShieldMaterial);
    TestNotNull(TEXT("Pickup sprite material exists"), PickupMaterial);
    if (!Muzzle || !Impact || !Pickup || !EffectMaterial || !ShieldMaterial || !PickupMaterial)
        return false;

    AddInfo(FString::Printf(TEXT("Muzzle source IsLooping=%s; runtime lifespan cap=%.2fs"),
                            Muzzle->IsLooping() ? TEXT("true") : TEXT("false"),
                            AWVisualConfig::MuzzleFlashLifespan));
    TestTrue(TEXT("A looping muzzle source is forcibly bounded to one short flash"),
             !Muzzle->IsLooping() || AWVisualConfig::MuzzleFlashLifespan <= 0.2f);
    TestFalse(TEXT("Impact explosion and smoke system is finite"), Impact->IsLooping());
    TestFalse(TEXT("Pickup sparkle runs once"), Pickup->IsLooping());
    TestTrue(TEXT("Impact smoke remains visible after projectile arrival"),
             AWVisualConfig::ImpactVFXLifespan >= 1.f);
    TestTrue(TEXT("Plan hologram supports the tank's skeletal cannon"),
             EffectMaterial->GetUsageByFlag(MATUSAGE_SkeletalMesh));
    TestTrue(TEXT("Pickup material supports Niagara sprites"),
             PickupMaterial->GetUsageByFlag(MATUSAGE_NiagaraSprites));

    bool bUsesPickupMaterial = false;
    for (const FNiagaraEmitterHandle &Handle : Pickup->GetEmitterHandles())
        if (const FVersionedNiagaraEmitterData *EmitterData = Handle.GetEmitterData())
            for (const UNiagaraRendererProperties *Renderer : EmitterData->GetRenderers())
                if (const UNiagaraSpriteRendererProperties *Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderer))
                    bUsesPickupMaterial |= Sprite->Material == PickupMaterial;
    TestTrue(TEXT("Pickup system renders the Kenney star material"), bUsesPickupMaterial);

    FMetaData &MetaData = Impact->GetOutermost()->GetMetaData();
    TestEqual(TEXT("Impact uses the SimpleExplosion source"),
              FString(MetaData.GetValue(Impact, TEXT("AutomataWar.SourcePackage"))),
              FString(TEXT("/Niagara/DefaultAssets/Templates/Systems/SimpleExplosion.SimpleExplosion")));
    TestEqual(TEXT("Pickup uses the radial burst source"),
              FString(Pickup->GetOutermost()->GetMetaData().GetValue(Pickup, TEXT("AutomataWar.SourcePackage"))),
              FString(TEXT("/Niagara/DefaultAssets/Templates/Systems/RadialBurst.RadialBurst")));
    TestTrue(TEXT("Shield shell is translucent"), ShieldMaterial->GetBlendMode() == BLEND_Translucent);
    TestTrue(TEXT("Shield shell is unlit energy"),
             ShieldMaterial->GetShadingModels().HasShadingModel(MSM_Unlit));
    TestTrue(TEXT("Shield shell renders from inside and outside"), ShieldMaterial->IsTwoSided());
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaProceduralScenery, "AutomataWar.Visual.ArenaTheme.ProceduralScenery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FArenaProceduralScenery::RunTest(const FString& Parameters)
{
    // A small heterogeneous fixture exercises tall silhouettes and short foreground props.
    const TArray<FAWSceneryShape> Shapes = {{0.45f, 1.25f}, {0.30f, 0.5f}, {0.55f, 1.5f}, {0.18f, 0.30f}};
    int32 PreviousCount = 0;
    for (const int32 Size : {8, 16, 32})
    {
        const auto Layout = UAWArenaSceneryComponent::GenerateLayout(Size, Size, 12345, EAWArenaTheme::Industrial, Shapes, 0.65f, 40);
        const auto Replay = UAWArenaSceneryComponent::GenerateLayout(Size, Size, 12345, EAWArenaTheme::Industrial, Shapes, 0.65f, 40);
        const auto OtherSeed = UAWArenaSceneryComponent::GenerateLayout(Size, Size, 67890, EAWArenaTheme::Industrial, Shapes, 0.65f, 40);
        const auto OtherTheme = UAWArenaSceneryComponent::GenerateLayout(Size, Size, 12345, EAWArenaTheme::Arcade, Shapes, 0.65f, 40);
        TestTrue(TEXT("Prop count scales with arena size"), Layout.Num() > PreviousCount);
        PreviousCount = Layout.Num();
        TestTrue(TEXT("Bounded number of objects"), Layout.Num() <= 40);
        TestEqual(TEXT("Repeat initialization has the same count"), Layout.Num(), Replay.Num());
        for (int32 I = 0; I < Layout.Num(); ++I)
        {
            const FAWSceneryPlacement& P = Layout[I];
            if (Replay.IsValidIndex(I))
            {
                TestEqual(TEXT("Deterministic mesh choice"), P.ShapeIndex, Replay[I].ShapeIndex);
                TestTrue(TEXT("Deterministic position and yaw"), P.Position.Equals(Replay[I].Position) && P.Yaw == Replay[I].Yaw);
            }
            const float R = P.RadiusCells;
            const float Inner = UAWArenaSceneryComponent::InnerClearanceCells;
            const float Outer = UAWArenaThemeAsset::SceneMarginCells;
            TestTrue(TEXT("Full footprint is outside existing walls"),
                P.Position.X + R <= -Inner + 0.001f || P.Position.X - R >= Size + Inner - 0.001f ||
                P.Position.Y + R <= -Inner + 0.001f || P.Position.Y - R >= Size + Inner - 0.001f);
            TestTrue(TEXT("Full footprint fits exterior frame"),
                P.Position.X - R >= -Outer - 0.001f && P.Position.X + R <= Size + Outer + 0.001f &&
                P.Position.Y - R >= -Outer - 0.001f && P.Position.Y + R <= Size + Outer + 0.001f);
            if (P.Position.X < 0 && P.Position.Y >= 0 && P.Position.Y <= Size)
                TestTrue(TEXT("Foreground decor is short"), Shapes[P.ShapeIndex].HeightCells <= 0.72f);
            for (int32 J = 0; J < I; ++J)
            {
                const float Gap = R + Layout[J].RadiusCells + UAWArenaSceneryComponent::SeparationCells;
                TestTrue(TEXT("No overlapping decorative footprints"),
                    FVector2D::DistSquared(P.Position, Layout[J].Position) + 0.001 >= Gap * Gap);
            }
        }
        TestTrue(TEXT("Different seeds change the layout"), Layout.Num() > 0 && OtherSeed.Num() > 0 &&
            !Layout[0].Position.Equals(OtherSeed[0].Position));
        TestTrue(TEXT("Different themes change the layout"), Layout.Num() > 0 && OtherTheme.Num() > 0 &&
            !Layout[0].Position.Equals(OtherTheme[0].Position));
    }
    TestTrue(TEXT("Missing meshes are safe"), UAWArenaSceneryComponent::GenerateLayout(16,16,1,EAWArenaTheme::Arcade,{},0.65f,40).IsEmpty());
    TestTrue(TEXT("Density zero disables decorative generation"), UAWArenaSceneryComponent::GenerateLayout(16,16,1,EAWArenaTheme::Arcade,Shapes,0.f,40).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaSceneryTerrainHeight, "AutomataWar.Visual.ArenaTheme.SceneryTerrainHeight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FArenaSceneryTerrainHeight::RunTest(const FString& Parameters)
{
    double Z = 0.0;
    const FVector A(0, 0, 0), B(100, 0, 100), C(0, 100, 200);
    TestTrue(TEXT("Point inside terrain triangle"), UAWArenaSceneryComponent::SampleTriangleHeight(A,B,C,FVector2D(25,25),Z));
    TestTrue(TEXT("Height is interpolated on the actual slope"), FMath::IsNearlyEqual(Z,75.0));
    TestFalse(TEXT("Outside triangle rejected"), UAWArenaSceneryComponent::SampleTriangleHeight(A,B,C,FVector2D(100,100),Z));
    TestFalse(TEXT("Degenerate triangle rejected"), UAWArenaSceneryComponent::SampleTriangleHeight(A,A,C,FVector2D(0,20),Z));
    return true;
}


#endif