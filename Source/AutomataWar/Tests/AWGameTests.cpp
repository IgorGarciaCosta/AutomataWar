/**
 * @file AWGameTests.cpp
 * @brief Focused game-layer storage and command-label tests.
 */

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "AutomataWar/Core/AutomataRules.h"
#include "AutomataWar/Core/Replay/AutomataReplay.h"
#include "AutomataWar/Core/Sim/AutomataSimulation.h"
#include "AutomataWar/AI/AWAIPlanner.h"
#include "AutomataWar/Game/AWReplayService.h"
#include "AutomataWar/Game/AWSubmissionState.h"
#include "AutomataWar/Net/AWDesyncDetector.h"
#include <algorithm>

namespace
{
    /** Build a valid walled arena snapshot for focused AI planner tests. */
    Automata::SimConfig MakeAIConfig(int32 Width, int32 Height, int32 AIActionPoints)
    {
        Automata::SimConfig Config;
        Config.gridWidth = Width;
        Config.gridHeight = Height;
        Config.seed = 12345;
        Config.startingRobot = 1;
        Config.initialActionPoints = {100, AIActionPoints};
        Config.initialState.gridWidth = Width;
        Config.initialState.gridHeight = Height;
        Config.initialState.grid.assign(static_cast<size_t>(Width * Height), Automata::CellType::Empty);
        Config.initialState.obstacleHealth.assign(static_cast<size_t>(Width * Height), 0);
        Config.initialState.actionPointItemValues.assign(static_cast<size_t>(Width * Height), 0);
        for (int32 X = 0; X < Width; ++X)
        {
            Config.initialState.grid[static_cast<size_t>(X)] = Automata::CellType::Wall;
            Config.initialState.grid[static_cast<size_t>((Height - 1) * Width + X)] = Automata::CellType::Wall;
        }
        for (int32 Y = 0; Y < Height; ++Y)
        {
            Config.initialState.grid[static_cast<size_t>(Y * Width)] = Automata::CellType::Wall;
            Config.initialState.grid[static_cast<size_t>(Y * Width + Width - 1)] = Automata::CellType::Wall;
        }
        Config.initialState.robotX = {1, Width - 2};
        Config.initialState.robotY = {1, Height - 2};
        Config.initialState.robotFacing = {Automata::Dir::South, Automata::Dir::North};
        Config.initialState.robotCannonFacing = Config.initialState.robotFacing;
        return Config;
    }

    /** Run a planned slot-one queue with the same AP reservation used by authoritative submission. */
    Automata::MatchResult ProjectAIPlan(const Automata::SimConfig &Config,
                                        TConstArrayView<EAWCommand> Commands,
                                        Automata::Simulation &OutSimulation)
    {
        Automata::SimConfig Projection = Config;
        Projection.initialActionPoints[1] = FMath::Max(
            0, Config.initialActionPoints[1] - GetProgramActionPointCost(Commands));
        const TArray<EAWCommand> UnknownHumanProgram;
        return OutSimulation.RunMatch(UnknownHumanProgram, Commands, Projection);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplayFilenameSafety, "AutomataWar.Game.Replay.FilenameSafety",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FReplayFilenameSafety::RunTest(const FString &Parameters)
{
    const FString Safe = FAWReplayService::SanitizeFilename(TEXT("../../my<replay>?"));
    TestEqual(TEXT("Only safe filename characters remain"), Safe, FString(TEXT("myreplay")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplayMaximumPayloadSmall, "AutomataWar.Game.Replay.MaximumPayloadSmall",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FReplayMaximumPayloadSmall::RunTest(const FString &Parameters)
{
    Automata::ReplayData Replay;
    Replay.commandsA.Init(EAWCommand::Move, Automata::MaxCommands);
    Replay.commandsB.Init(EAWCommand::Fire, Automata::MaxCommands);
    TestTrue(TEXT("Maximum replay stays below 1 KiB"), Automata::EncodeReplay(Replay).size() < 1024);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommandLabels, "AutomataWar.Game.Commands.Labels",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommandLabels::RunTest(const FString &Parameters)
{
    TestEqual(TEXT("Move label"), FString(LexToString(EAWCommand::Move)), FString(TEXT("MOVE")));
    TestEqual(TEXT("Fire label"), FString(LexToString(EAWCommand::Fire)), FString(TEXT("FIRE")));
    TestEqual(TEXT("Left label"), FString(LexToString(EAWCommand::TurnLeft)), FString(TEXT("TURN LEFT")));
    TestEqual(TEXT("Right label"), FString(LexToString(EAWCommand::TurnRight)), FString(TEXT("TURN RIGHT")));
    TestEqual(TEXT("Cannon left label"), FString(LexToString(EAWCommand::TurnCannonLeft)), FString(TEXT("TURN CANNON LEFT")));
    TestEqual(TEXT("Cannon right label"), FString(LexToString(EAWCommand::TurnCannonRight)), FString(TEXT("TURN CANNON RIGHT")));
    TestEqual(TEXT("Wait label"), FString(LexToString(EAWCommand::Wait)), FString(TEXT("WAIT")));
    TestEqual(TEXT("Shield label"), FString(LexToString(EAWCommand::ChargeShield)), FString(TEXT("CHARGE SHIELD")));
    TestEqual(TEXT("Accelerate label"), FString(LexToString(EAWCommand::Accelerate)), FString(TEXT("ACCELERATE")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMatchDifficultyBudgets, "AutomataWar.Game.Match.DifficultyBudgets",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify every setup preset maps to its intended symmetric AP budget. */
bool FMatchDifficultyBudgets::RunTest(const FString &Parameters)
{
    TestEqual(TEXT("Easy starts at 150% AP"), GetStartingActionPoints(EAWDifficulty::Easy),
              Automata::InitialActionPoints * 3 / 2);
    TestEqual(TEXT("Normal preserves the baseline AP"), GetStartingActionPoints(EAWDifficulty::Normal),
              Automata::InitialActionPoints);
    TestEqual(TEXT("Hard starts at 75% AP"), GetStartingActionPoints(EAWDifficulty::Hard),
              Automata::InitialActionPoints * 3 / 4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAICommandQueues, "AutomataWar.Game.AI.CommandQueues",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAICommandQueues::RunTest(const FString &Parameters)
{
    Automata::SimConfig Config = MakeAIConfig(5, 5, 100);
    Config.initialState.robotX = {1, 3};
    Config.initialState.robotY = {2, 2};
    Config.initialState.robotFacing = {Automata::Dir::South, Automata::Dir::North};
    Config.initialState.robotCannonFacing = {Automata::Dir::East, Automata::Dir::West};

    const TArray<EAWCommand> Easy = AutomataAI::GenerateCommandQueue(EAWDifficulty::Easy, 7, Config);
    const TArray<EAWCommand> Normal = AutomataAI::GenerateCommandQueue(EAWDifficulty::Normal, 7, Config);
    const TArray<EAWCommand> Hard = AutomataAI::GenerateCommandQueue(EAWDifficulty::Hard, 7, Config);

    TestTrue(TEXT("Every difficulty produces commands"), !Easy.IsEmpty() && !Normal.IsEmpty() && !Hard.IsEmpty());
    TestTrue(TEXT("Easy queue respects AP"), GetProgramActionPointCost(Easy) <= 100);
    TestTrue(TEXT("Normal queue respects AP"), GetProgramActionPointCost(Normal) <= 100);
    TestTrue(TEXT("Hard queue respects AP"), GetProgramActionPointCost(Hard) <= 100);
    TestTrue(TEXT("Same state and seed stay deterministic"),
             Hard == AutomataAI::GenerateCommandQueue(EAWDifficulty::Hard, 7, Config));
    Config.initialActionPoints[1] = 0;
    TestEqual(TEXT("Zero AP still yields a valid wait"),
              AutomataAI::GenerateCommandQueue(EAWDifficulty::Hard, 7, Config)[0], EAWCommand::Wait);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAITacticalPlanning, "AutomataWar.Game.AI.TacticalPlanning",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify the planner reacts to aim, blockers, pickups, AP survival, and difficulty depth. */
bool FAITacticalPlanning::RunTest(const FString &Parameters)
{
    Automata::SimConfig AimConfig = MakeAIConfig(5, 5, 100);
    AimConfig.initialState.robotX = {1, 3};
    AimConfig.initialState.robotY = {2, 2};
    AimConfig.initialState.robotFacing[1] = Automata::Dir::North;
    AimConfig.initialState.robotCannonFacing[1] = Automata::Dir::North;
    const TArray<EAWCommand> AimPlan = AutomataAI::GenerateCommandQueue(
        EAWDifficulty::Normal, 11, AimConfig);
    Automata::Simulation AimSimulation;
    const Automata::MatchResult AimResult = ProjectAIPlan(AimConfig, AimPlan, AimSimulation);
    TestTrue(TEXT("AI turns toward and fires on a visible enemy"),
             AimPlan.Contains(EAWCommand::Fire) && AimResult.finalHP[0] < Automata::MaxHP);

    Automata::SimConfig PickupConfig = MakeAIConfig(7, 7, 60);
    PickupConfig.initialState.robotX = {1, 3};
    PickupConfig.initialState.robotY = {1, 3};
    PickupConfig.initialState.robotFacing[1] = Automata::Dir::North;
    PickupConfig.initialState.robotCannonFacing[1] = Automata::Dir::North;
    const size_t BlockingCell = static_cast<size_t>(2 * PickupConfig.gridWidth + 3);
    PickupConfig.initialState.grid[BlockingCell] = Automata::CellType::Cover;
    PickupConfig.initialState.obstacleHealth[BlockingCell] = Automata::ObstacleMaxHealth;
    const size_t PickupCell = static_cast<size_t>(3 * PickupConfig.gridWidth + 2);
    PickupConfig.initialState.grid[PickupCell] = Automata::CellType::ActionPointItem;
    PickupConfig.initialState.actionPointItemValues[PickupCell] = Automata::ActionPointItemMaxValue;
    const TArray<EAWCommand> PickupPlan = AutomataAI::GenerateCommandQueue(
        EAWDifficulty::Easy, 17, PickupConfig);
    Automata::Simulation PickupSimulation;
    ProjectAIPlan(PickupConfig, PickupPlan, PickupSimulation);
    const bool bCollectedPickup = std::any_of(
        PickupSimulation.GetEvents().begin(), PickupSimulation.GetEvents().end(),
        [](const Automata::SimEvent &Event)
        {
            return Event.robot == 1 && Event.type == Automata::EventType::ActionPointsCollected;
        });
    TestTrue(TEXT("AI routes around blocked movement to collect AP"), bCollectedPickup);

    Automata::SimConfig ReserveConfig = MakeAIConfig(5, 5, 25);
    ReserveConfig.initialState.robotX = {1, 3};
    ReserveConfig.initialState.robotY = {2, 2};
    ReserveConfig.initialState.robotCannonFacing[1] = Automata::Dir::West;
    const TArray<EAWCommand> ReservePlan = AutomataAI::GenerateCommandQueue(
        EAWDifficulty::Hard, 23, ReserveConfig);
    Automata::Simulation ReserveSimulation;
    const Automata::MatchResult ReserveResult = ProjectAIPlan(
        ReserveConfig, ReservePlan, ReserveSimulation);
    TestTrue(TEXT("Nonlethal plan preserves enough AP for another paid action"),
             ReserveResult.finalHP[0] > 0 &&
                 ReserveResult.finalActionPoints[1] >= GetMinimumPositiveActionPointCost());
    TestTrue(TEXT("AP reserve still permits useful damage"), ReserveResult.finalHP[0] < Automata::MaxHP);

    Automata::SimConfig LethalConfig = ReserveConfig;
    LethalConfig.initialActionPoints[1] = GetActionPointCost(EAWCommand::Fire);
    LethalConfig.initialState.robotHP[0] = Automata::ProjectileDamage;
    const TArray<EAWCommand> LethalPlan = AutomataAI::GenerateCommandQueue(
        EAWDifficulty::Hard, 29, LethalConfig);
    Automata::Simulation LethalSimulation;
    const Automata::MatchResult LethalResult = ProjectAIPlan(
        LethalConfig, LethalPlan, LethalSimulation);
    TestTrue(TEXT("Lethal plan may spend the final AP"),
             LethalResult.finalHP[0] == 0 && LethalResult.finalActionPoints[1] == 0);

    Automata::SimConfig DeepConfig = MakeAIConfig(
        Automata::ExpandedGridWidth, Automata::ExpandedGridHeight,
        GetStartingActionPoints(EAWDifficulty::Hard));
    DeepConfig.initialState.robotX = {1, Automata::ExpandedGridWidth - 2};
    DeepConfig.initialState.robotY = {1, Automata::ExpandedGridHeight - 2};
    DeepConfig.initialState.robotFacing[1] = Automata::Dir::North;
    DeepConfig.initialState.robotCannonFacing[1] = Automata::Dir::North;
    const TArray<EAWCommand> EasyDeepPlan = AutomataAI::GenerateCommandQueue(
        EAWDifficulty::Easy, 31, DeepConfig);
    const TArray<EAWCommand> HardDeepPlan = AutomataAI::GenerateCommandQueue(
        EAWDifficulty::Hard, 31, DeepConfig);
    Automata::Simulation EasyDeepSimulation;
    Automata::Simulation HardDeepSimulation;
    const Automata::MatchResult EasyDeepResult = ProjectAIPlan(
        DeepConfig, EasyDeepPlan, EasyDeepSimulation);
    const Automata::MatchResult HardDeepResult = ProjectAIPlan(
        DeepConfig, HardDeepPlan, HardDeepSimulation);
    TestTrue(TEXT("Hard planning depth reaches attacks unavailable to Easy"),
             HardDeepResult.finalHP[0] < EasyDeepResult.finalHP[0]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAISurvivalBehavior, "AutomataWar.Game.AI.SurvivalBehavior",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAISurvivalBehavior::RunTest(const FString &Parameters)
{
    // Place an attractive pickup away from the player, with insufficient AP to pursue both goals.
    Automata::SimConfig Classic = MakeAIConfig(9, 9, 30);
    Classic.initialState.robotX = {2, 6};
    Classic.initialState.robotY = {1, 6};
    Classic.initialState.robotFacing[1] = Automata::Dir::East;
    Classic.initialState.robotCannonFacing[1] = Automata::Dir::East;
    const size_t Pickup = static_cast<size_t>(6 * Classic.gridWidth + 7);
    Classic.initialState.grid[Pickup] = Automata::CellType::ActionPointItem;
    Classic.initialState.actionPointItemValues[Pickup] = Automata::ActionPointItemMaxValue;
    Automata::SimConfig Survival = Classic;
    Survival.rules.Type = EAWMatchRuleType::Survival;
    Survival.rules.RemainingRounds = 5;

    const auto ClassicPlan = AutomataAI::GenerateCommandQueue(EAWDifficulty::Normal, 41, Classic);
    const auto SurvivalPlan = AutomataAI::GenerateCommandQueue(EAWDifficulty::Normal, 41, Survival);
    Automata::Simulation ClassicProjection, SurvivalProjection;
    ProjectAIPlan(Classic, ClassicPlan, ClassicProjection);
    ProjectAIPlan(Survival, SurvivalPlan, SurvivalProjection);
    const auto Distance = [](const Automata::RoundState& State)
    {
        return FMath::Abs(State.robotX[1] - State.robotX[0]) +
               FMath::Abs(State.robotY[1] - State.robotY[0]);
    };
    const int32 ClassicDistance = Distance(ClassicProjection.GetFinalState());
    const int32 SurvivalDistance = Distance(SurvivalProjection.GetFinalState());
    AddInfo(FString::Printf(TEXT("Distance after round: Classic=%d, Survival=%d"), ClassicDistance, SurvivalDistance));
    TestTrue(TEXT("Survival pursues the player more directly than Classic"), SurvivalDistance < ClassicDistance);
    TestTrue(TEXT("Survival queue respects AP"), GetProgramActionPointCost(SurvivalPlan) <= 30);
    TestTrue(TEXT("Survival is deterministic"),
             SurvivalPlan == AutomataAI::GenerateCommandQueue(EAWDifficulty::Normal, 41, Survival));
    TestTrue(TEXT("Classic remains deterministic after using Survival"),
             ClassicPlan == AutomataAI::GenerateCommandQueue(EAWDifficulty::Normal, 41, Classic));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSubmissionStateFlow, "AutomataWar.Game.Submission.StateFlow",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify queue replacement, withdrawal, timeout, and round-reset bookkeeping. */
bool FSubmissionStateFlow::RunTest(const FString &Parameters)
{
    FAWSubmissionState State;
    int32 CostDelta = 0;

    const TArray<EAWCommand> FirstQueue = {EAWCommand::Move, EAWCommand::Fire};
    TestTrue(TEXT("Initial queue is accepted"), State.TrySubmit(0, FirstQueue, 100, CostDelta).bSuccess);
    TestEqual(TEXT("Initial queue reserves its full cost"), CostDelta, 30);
    TestTrue(TEXT("Submitted slot is locked"), State.IsSubmitted(0));

    const TArray<EAWCommand> ReplacementQueue = {EAWCommand::TurnLeft};
    TestTrue(TEXT("Replacement queue is accepted"), State.TrySubmit(0, ReplacementQueue, 70, CostDelta).bSuccess);
    TestEqual(TEXT("Cheaper replacement refunds only the difference"), CostDelta, -25);
    TestTrue(TEXT("Withdrawal reopens the slot"), State.Withdraw(0).bSuccess);
    TestFalse(TEXT("Withdrawn slot is no longer submitted"), State.IsSubmitted(0));
    TestEqual(TEXT("Withdrawal retains the accepted queue for timeout"),
              State.GetCommands(0)[0], EAWCommand::TurnLeft);

    TestTrue(TEXT("Retained queue can finalize at timeout"), State.ExpireSlot(0, 95, CostDelta));
    TestEqual(TEXT("Retained queue requires no additional reservation"), CostDelta, 0);
    TestTrue(TEXT("Timed-out slot becomes submitted"), State.IsSubmitted(0));

    State.ResetForRound();
    TestFalse(TEXT("Round reset unlocks slot zero"), State.IsSubmitted(0));
    TestFalse(TEXT("Round reset unlocks slot one"), State.IsSubmitted(1));
    TestTrue(TEXT("Round reset installs valid wait fallbacks"),
             State.GetCommands(0) == TArray<EAWCommand>{EAWCommand::Wait} &&
                 State.GetCommands(1) == TArray<EAWCommand>{EAWCommand::Wait});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FResolvedRoundPayload, "AutomataWar.Game.Replay.ResolvedRoundPayload",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify the reflected aggregate preserves every replay input at the Core boundary. */
bool FResolvedRoundPayload::RunTest(const FString &Parameters)
{
    FAWResolvedRound Round;
    Round.RoundNumber = 4;
    Round.StartingSlot = 1;
    Round.Seed = 987654321;
    Round.InitialActionPoints0 = 45;
    Round.InitialActionPoints1 = 60;
    Round.InitialEffects0.bShieldCharged = true;
    Round.InitialEffects1.ExtraAmmoRounds = 2;
    Round.InitialArenaState = {1, 2, 3, 4};
    Round.Commands0 = {EAWCommand::Move, EAWCommand::Fire};
    Round.Commands1 = {EAWCommand::Wait};
    Round.bResolved = true;

    TestTrue(TEXT("Complete aggregate is replay-ready"), Round.IsReadyForReplay());
    const Automata::ReplayData Data = MakeReplayData(Round);
    const FAWResolvedRound Restored = MakeResolvedRound(Data);
    TestEqual(TEXT("Starting slot survives conversion"), Restored.StartingSlot, Round.StartingSlot);
    TestEqual(TEXT("Seed survives conversion"), Restored.Seed, Round.Seed);
    TestEqual(TEXT("Player zero AP survives conversion"),
              Restored.InitialActionPoints0, Round.InitialActionPoints0);
    TestEqual(TEXT("Player one AP survives conversion"),
              Restored.InitialActionPoints1, Round.InitialActionPoints1);
    TestTrue(TEXT("Player zero effects survive conversion"), Restored.InitialEffects0.bShieldCharged);
    TestEqual(TEXT("Player one effects survive conversion"), Restored.InitialEffects1.ExtraAmmoRounds, 2);
    TestEqual(TEXT("Arena state survives conversion"), Restored.InitialArenaState, Round.InitialArenaState);
    TestEqual(TEXT("Player zero commands survive conversion"), Restored.Commands0, Round.Commands0);
    TestEqual(TEXT("Player one commands survive conversion"), Restored.Commands1, Round.Commands1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDesyncDetectorMismatch, "AutomataWar.Game.Net.DesyncMismatch",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Verify deterministic verification accepts the authority hash and rejects a changed hash. */
bool FDesyncDetectorMismatch::RunTest(const FString &Parameters)
{
    const TArray<EAWCommand> Commands0 = {EAWCommand::Move, EAWCommand::Wait};
    const TArray<EAWCommand> Commands1 = {EAWCommand::TurnLeft, EAWCommand::Wait};
    Automata::SimConfig Config;
    Config.seed = 2468;
    Automata::Simulation Simulation;
    Simulation.RunMatch(Commands0, Commands1, Config);
    const uint64 AuthorityHash = Simulation.GetFinalHash();

    TestTrue(TEXT("Matching authoritative hash passes"),
             FAWDesyncDetector::VerifyMatch(Commands0, Commands1, Config, AuthorityHash));
    AddExpectedError(TEXT("DESYNC DETECTED"), EAutomationExpectedErrorFlags::Contains, 1);
    TestFalse(TEXT("Changed authoritative hash is rejected"),
              FAWDesyncDetector::VerifyMatch(Commands0, Commands1, Config, AuthorityHash ^ 1));
    return true;
}

#endif