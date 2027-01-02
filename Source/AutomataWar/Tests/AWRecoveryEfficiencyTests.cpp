#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AutomataWar/Core/Sim/AutomataMatchRules.h"
#include "AutomataWar/Core/Replay/AWReplayController.h"

using namespace Automata;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAWRecoveryRulesTest, "AutomataWar.Core.Challenges.Recovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAWRecoveryRulesTest::RunTest(const FString&)
{
    SimConfig C;
    C.gridWidth = C.gridHeight = 8;
    Simulation Generator;
    Generator.RunMatch({}, {}, C);
    C.initialState = Generator.GetFinalState();
    for (int32 Y = 1; Y < 7; ++Y)
        for (int32 X = 1; X < 7; ++X)
        {
            const int32 I = Y*8+X;
            C.initialState.grid[I] = CellType::Empty;
            C.initialState.obstacleHealth[I] = 0;
            C.initialState.actionPointItemValues[I] = 0;
        }
    C.rules.Type = EAWMatchRuleType::Recovery;
    C.rules.ExtractionX = 1;
    C.rules.ExtractionY = 2;
    C.initialActionPoints = {0, 500};
    Simulation Sim;
    const MatchResult Win = Sim.RunMatch({EAWCommand::Move, EAWCommand::Move}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Reaching artifact wins even on last paid move"), Win.bMatchEnded && Win.outcome == MatchOutcome::Robot0Wins);
    TestTrue(TEXT("Recovery reason"), Win.endReason == EAWMatchEndReason::Recovery);
    TestEqual(TEXT("Commands cease immediately"), Win.stepsExecuted, 1);
    TestEqual(TEXT("Tank stops on the artifact cell"), Sim.GetFinalState().robotY[0], 2);

    C.initialEffects[0].bAccelerateNextMove = true;
    const MatchResult Boosted = Sim.RunMatch({EAWCommand::Move}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Accelerated movement collects on first crossed target"), Boosted.endReason == EAWMatchEndReason::Recovery && Sim.GetFinalState().robotY[0] == 2);
    C.initialEffects[0] = {};
    const MatchResult Loss = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Zero AP outside artifact loses"), Loss.bMatchEnded && Loss.outcome == MatchOutcome::Robot1Wins && Loss.endReason == EAWMatchEndReason::ActionPoints);
    C.initialActionPoints[0] = 100;
    const MatchResult Continue = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestFalse(TEXT("Positive AP outside artifact continues"), Continue.bMatchEnded);
    C.initialState.robotHP[0] = 0;
    const MatchResult Dead = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Player destruction loses"), Dead.bMatchEnded && Dead.endReason == EAWMatchEndReason::Health && Dead.outcome == MatchOutcome::Robot1Wins);
    C.initialState.robotHP[0] = MaxHP;
    C.initialState.robotHP[1] = 0;
    const MatchResult OpponentDead = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestFalse(TEXT("Opponent destruction is not the mission objective"), OpponentDead.bMatchEnded);
    C.initialState.robotHP[1] = MaxHP;
    C.initialState.robotX[1] = 1;
    C.initialState.robotY[1] = 2;
    TestFalse(TEXT("Enemy cannot collect artifact"), Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C).bMatchEnded);
    C.initialState.robotX[1] = 6;
    C.initialState.robotY[1] = 6;
    ReplayData Replay;
    Replay.rules = C.rules;
    Replay.initialState = EncodeRoundState(C.initialState);
    Replay.initialActionPointsA = 0;
    Replay.commandsA = {EAWCommand::Move};
    Replay.commandsB = {EAWCommand::Wait};
    const ReplayDecodeResult Decoded = DecodeReplay(EncodeReplay(Replay));
    TestTrue(TEXT("Recovery replay round trip"), Decoded.Ok());
    TestEqual(TEXT("Extraction coordinate survives"), Decoded.data.rules.ExtractionY, 2);
    FAWReplayController Controller;
    TestTrue(TEXT("Challenge replay reconstructs"), Controller.Initialize(Decoded.data));
    TestTrue(TEXT("Replay uses same strategy"), Controller.GetResult().endReason == EAWMatchEndReason::Recovery);
    Replay.version = ThemeReplayVersion;
    const auto Legacy = DecodeReplay(EncodeReplay(Replay));
    TestTrue(TEXT("v10 still decodes as classic"), Legacy.Ok() && Legacy.data.rules.Type == EAWMatchRuleType::Classic);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecoveryArena, "AutomataWar.Core.Challenges.RecoveryArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FRecoveryArena::RunTest(const FString&)
{
    for (int32 Size : {8, 16, 32})
    {
        SimConfig C;
        C.gridWidth = C.gridHeight = Size;
        C.seed = 10262026;
        Simulation Generator;
        Generator.RunMatch({}, {}, C);
        auto State = Generator.GetFinalState();
        auto Other = State;
        FAWMatchRuleConfig A, B;
        A.Type = B.Type = EAWMatchRuleType::Recovery;
        const auto& Rules = GetMatchRules(A.Type);
        TestTrue(TEXT("Reachable artifact selected"), Rules.PrepareArena(State, A, 500, 10262026));
        TestTrue(TEXT("Same seed selects artifact"), Rules.PrepareArena(Other, B, 500, 10262026));
        TestEqual(TEXT("Deterministic X"), A.ExtractionX, B.ExtractionX);
        TestEqual(TEXT("Deterministic Y"), A.ExtractionY, B.ExtractionY);
        if (A.ExtractionX >= 0 && A.ExtractionY >= 0)
        {
            TestTrue(TEXT("Empty target cell"), State.grid[A.ExtractionY * Size + A.ExtractionX] == CellType::Empty);
            TestTrue(TEXT("Minimum separation"), FMath::Abs(A.ExtractionX-State.robotX[0]) + FMath::Abs(A.ExtractionY-State.robotY[0]) >= FMath::Max(4, Size/4));
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAWEfficiencyRulesTest, "AutomataWar.Core.Challenges.Efficiency",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAWEfficiencyRulesTest::RunTest(const FString&)
{
    SimConfig C;
    C.gridWidth = C.gridHeight = 8;
    Simulation Sim;
    Sim.RunMatch({}, {}, C);
    C.initialState = Sim.GetFinalState();
    C.rules.Type = EAWMatchRuleType::Efficiency;
    C.initialActionPoints = {100, 0};
    TestFalse(TEXT("Enemy AP depletion is not victory"), Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C).bMatchEnded);
    C.initialState.robotHP[1] = 0;
    const MatchResult Won = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Enemy destruction wins"), Won.bMatchEnded && Won.outcome == MatchOutcome::Robot0Wins && Won.endReason == EAWMatchEndReason::Health);
    C.initialState.robotHP[1] = MaxHP;
    C.initialActionPoints[0] = 0;
    const MatchResult Lost = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Player AP depletion loses"), Lost.bMatchEnded && Lost.outcome == MatchOutcome::Robot1Wins && Lost.endReason == EAWMatchEndReason::ActionPoints);
    C.initialState.robotHP[0] = 0;
    const MatchResult Dead = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Player destruction loses"), Dead.bMatchEnded && Dead.outcome == MatchOutcome::Robot1Wins && Dead.endReason == EAWMatchEndReason::Health);
    ReplayData Replay;
    Replay.rules = C.rules;
    Replay.initialState = EncodeRoundState(C.initialState);
    C.initialState.robotHP[0] = MaxHP;
    Replay.initialState = EncodeRoundState(C.initialState);
    Replay.initialActionPointsA = 0;
    Replay.initialActionPointsB = 0;
    Replay.commandsA = {EAWCommand::Wait};
    Replay.commandsB = {EAWCommand::Wait};
    const ReplayDecodeResult Decoded = DecodeReplay(EncodeReplay(Replay));
    TestTrue(TEXT("Efficiency replay round trip"), Decoded.Ok() && Decoded.data.rules.Type == EAWMatchRuleType::Efficiency);
    FAWReplayController Controller;
    TestTrue(TEXT("Efficiency replay reconstructs"), Controller.Initialize(Decoded.data));
    TestTrue(TEXT("Replay preserves defeat"), Controller.GetResult().endReason == EAWMatchEndReason::ActionPoints);
    return true;
}
#endif
