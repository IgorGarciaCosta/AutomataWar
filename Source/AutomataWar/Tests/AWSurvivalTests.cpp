#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AutomataWar/Core/Sim/AutomataMatchRules.h"
#include "AutomataWar/Core/Replay/AWReplayController.h"

using namespace Automata;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalChallenge, "AutomataWar.Core.Challenges.Survival",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSurvivalChallenge::RunTest(const FString&)
{
    SimConfig C;
    C.gridWidth = C.gridHeight = 8;
    Simulation Generator;
    Generator.RunMatch({}, {}, C);
    C.initialState = Generator.GetFinalState();
    C.rules.Type = EAWMatchRuleType::Survival;
    C.rules.RemainingRounds = 5;
    C.initialActionPoints = {0, 0};
    const auto& Strategy = GetMatchRules(C.rules.Type);
    Simulation Sim;
    for (int32 Rounds = 5; Rounds > 1; --Rounds)
    {
        TestEqual(TEXT("Counter at start of round"), C.rules.RemainingRounds, Rounds);
        const auto Result = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
        TestFalse(TEXT("No early victory or AP defeat"), Result.bMatchEnded);
        C.initialState = Sim.GetFinalState();
        Strategy.AdvanceRound(C.rules);
    }
    TestEqual(TEXT("Last round"), C.rules.RemainingRounds, 1);
    const auto Victory = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Surviving final round wins"), Victory.bMatchEnded &&
        Victory.outcome == MatchOutcome::Robot0Wins && Victory.endReason == EAWMatchEndReason::Survival);
    C.initialState.robotHP[0] = 0;
    const auto Defeat = Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C);
    TestTrue(TEXT("Death on final round takes priority"), Defeat.bMatchEnded &&
        Defeat.outcome == MatchOutcome::Robot1Wins && Defeat.endReason == EAWMatchEndReason::Health);
    C.initialState.robotHP[0] = MaxHP;
    C.initialState.robotHP[1] = 0;
    C.rules.RemainingRounds = 2;
    TestFalse(TEXT("Enemy death does not grant early victory"),
        Sim.RunMatch({EAWCommand::Wait}, {EAWCommand::Wait}, C).bMatchEnded);
    C.initialState.robotHP[1] = MaxHP;
    C.rules.RemainingRounds = 1;
    ReplayData Replay;
    Replay.rules = C.rules;
    Replay.initialState = EncodeRoundState(C.initialState);
    Replay.commandsA = {EAWCommand::Wait};
    Replay.commandsB = {EAWCommand::Wait};
    const auto Decoded = DecodeReplay(EncodeReplay(Replay));
    TestTrue(TEXT("v12 survivor replay decodes"), Decoded.Ok());
    TestEqual(TEXT("Remaining rounds serialized"), Decoded.data.rules.RemainingRounds, 1);
    FAWReplayController Controller;
    TestTrue(TEXT("Survival replay reconstructs"), Controller.Initialize(Decoded.data));
    TestTrue(TEXT("Replay preserves survival victory"), Controller.GetResult().endReason == EAWMatchEndReason::Survival);
    Replay.rules.RemainingRounds = 0;
    TestFalse(TEXT("Invalid survival round count rejected"), DecodeReplay(EncodeReplay(Replay)).Ok());
    Replay.version = ChallengeReplayVersion;
    Replay.rules.Type = EAWMatchRuleType::Evacuation;
    Replay.rules.ExtractionX = 2;
    Replay.rules.ExtractionY = 2;
    const auto V11 = DecodeReplay(EncodeReplay(Replay));
    TestTrue(TEXT("v11 extraction replay remains supported"), V11.Ok() &&
        V11.data.rules.Type == EAWMatchRuleType::Evacuation && V11.data.rules.ExtractionX == 2);
    return true;
}
#endif
