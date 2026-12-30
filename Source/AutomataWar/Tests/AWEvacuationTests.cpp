#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AutomataWar/Core/Sim/AutomataMatchRules.h"
#include "AutomataWar/Core/Replay/AWReplayController.h"

using namespace Automata;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAWEvacuationRulesTest, "AutomataWar.Core.Challenges.Evacuation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAWEvacuationRulesTest::RunTest(const FString&)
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
    C.rules.Type = EAWMatchRuleType::Evacuation;
    C.rules.ExtractionX = 1;
    C.rules.ExtractionY = 2;
    C.initialActionPoints = {0, 500};
    Simulation Sim;
    const MatchResult Win = Sim.RunMatch({EAWCommand::Move, EAWCommand::Move}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Reaching extraction wins even on last paid move"), Win.bMatchEnded && Win.outcome == MatchOutcome::Robot0Wins);
    TestTrue(TEXT("Extraction reason"), Win.endReason == EAWMatchEndReason::Extraction);
    TestEqual(TEXT("Commands cease immediately"), Win.stepsExecuted, 1);
    TestEqual(TEXT("Tank stops on the extraction cell"), Sim.GetFinalState().robotY[0], 2);

    C.initialEffects[0].bAccelerateNextMove = true;
    const MatchResult Boosted = Sim.RunMatch({EAWCommand::Move}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Accelerated movement extracts on first crossed target"), Boosted.endReason == EAWMatchEndReason::Extraction && Sim.GetFinalState().robotY[0] == 2);
    C.initialEffects[0] = {};
    const MatchResult Loss = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Zero AP outside extraction loses"), Loss.bMatchEnded && Loss.outcome == MatchOutcome::Robot1Wins && Loss.endReason == EAWMatchEndReason::ActionPoints);
    C.initialActionPoints[0] = 100;
    const MatchResult Continue = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestFalse(TEXT("Positive AP outside extraction continues"), Continue.bMatchEnded);
    C.initialState.robotHP[0] = 0;
    const MatchResult Dead = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Player destruction loses"), Dead.bMatchEnded && Dead.endReason == EAWMatchEndReason::Health && Dead.outcome == MatchOutcome::Robot1Wins);
    C.initialState.robotHP[0] = MaxHP;
    C.initialState.robotHP[1] = 0;
    const MatchResult OpponentDead = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestFalse(TEXT("Opponent destruction is not the mission objective"), OpponentDead.bMatchEnded);
    C.initialState.robotHP[1] = MaxHP;
    ReplayData Replay;
    Replay.rules = C.rules;
    Replay.initialState = EncodeRoundState(C.initialState);
    Replay.initialActionPointsA = 0;
    Replay.commandsA = {EAWCommand::Move};
    Replay.commandsB = {EAWCommand::Wait};
    const ReplayDecodeResult Decoded = DecodeReplay(EncodeReplay(Replay));
    TestTrue(TEXT("Challenge replay round trip"), Decoded.Ok());
    TestEqual(TEXT("Extraction coordinate survives"), Decoded.data.rules.ExtractionY, 2);
    FAWReplayController Controller;
    TestTrue(TEXT("Challenge replay reconstructs"), Controller.Initialize(Decoded.data));
    TestTrue(TEXT("Replay uses same strategy"), Controller.GetResult().endReason == EAWMatchEndReason::Extraction);
    Replay.version = ThemeReplayVersion;
    const auto Legacy = DecodeReplay(EncodeReplay(Replay));
    TestTrue(TEXT("v10 still decodes as classic"), Legacy.Ok() && Legacy.data.rules.Type == EAWMatchRuleType::Classic);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacuationArena, "AutomataWar.Core.Challenges.ReachableExtraction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FEvacuationArena::RunTest(const FString&)
{
    const auto& Strategy = GetMatchRules(EAWMatchRuleType::Evacuation);
    TestEqual(TEXT("Evacuation starts with reduced AP"), Strategy.StartingAP(0, InitialActionPoints), 400);
    for (int32 Size : {8,16,32})
    {
        SimConfig C;
        C.gridWidth = C.gridHeight = Size;
        C.seed = 10262026;
        Simulation Gen;
        Gen.RunMatch({}, {}, C);
        auto State = Gen.GetFinalState();
        FAWMatchRuleConfig Rules;
        Rules.Type = EAWMatchRuleType::Evacuation;
        TestTrue(TEXT("Reachable cell is selected"), Strategy.PrepareArena(State, Rules, 400));
        if (Rules.ExtractionX >= 0 && Rules.ExtractionY >= 0)
            TestTrue(TEXT("Cell is traversable"), State.grid[Rules.ExtractionY*Size+Rules.ExtractionX] == CellType::Empty);
        for (auto Cell : State.grid)
            TestTrue(TEXT("Fixed AP budget has no AP pickups"), Cell != CellType::ActionPointItem);
    }
    return true;
}
#endif
