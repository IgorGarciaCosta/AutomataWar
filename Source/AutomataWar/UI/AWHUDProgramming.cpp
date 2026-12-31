#include "AWHUDWidget.h"
#include "AWScreenWidget.h"
#include "AutomataWar/Audio/AWAudioSubsystem.h"
#include "AutomataWar/Game/AWGameSubsystem.h"
#include "AutomataWar/Game/AWGameState.h"
#include "AutomataWar/Game/AWPlayerController.h"
#include "AutomataWar/Game/AWPlayerState.h"
#include "AutomataWar/Visual/AWArenaRenderer.h"
#include "AutomataWar/Visual/AWPlanVisualizationSubsystem.h"
#include "AutomataWar/Visual/AWVisualTypes.h"
#include "Components/Border.h"

namespace
{
    /** Decode the authoritative HP baseline stored for a round. */
    std::array<int32, 2> GetRoundInitialHealth(const FAWResolvedRound &Round)
    {
        Automata::RoundState State;
        return Automata::DecodeRoundState(
                   Round.InitialArenaState.GetData(), Round.InitialArenaState.Num(), State)
                   ? State.robotHP
                   : std::array<int32, 2>{Automata::MaxHP, Automata::MaxHP};
    }
}

void UAWHUDWidget::OnPhaseChanged(EAWMatchPhase NewPhase)
{
    switch (NewPhase)
    {
    case EAWMatchPhase::Programming:
        bReplayPlaying = false;
        ReplayController.Reset();
        bMatchResultPending = false;
        bExtractionAnimationPending = false;
        bExtractionAnimationPlayed = false;
        if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
            PlanVisualization->ClearAllPlans();
        SetAudioContext(EAWAudioContext::Planning);
        if (ReplayAutopsyScreenWidget)
        {
            if (AAWGameState *GS = GetWorld()->GetGameState<AAWGameState>())
            {
                const std::array<int32, 2> Health = GetRoundInitialHealth(GS->ResolvedRound);
                ReplayAutopsyScreenWidget->ResetProgrammingForNewRound(
                    Health[0], GS->GetActionPoints(0), Health[1], GS->GetActionPoints(1));
                ReplayAutopsyScreenWidget->SetSinglePlayerMode(bSinglePlayer);
            }
            ReplayAutopsyScreenWidget->SetProgrammingMode(true, false);
            if (const AAWGameState* GS = GetWorld()->GetGameState<AAWGameState>())
                if (GS->ResolvedRound.Rules.Type == EAWMatchRuleType::Survival)
                    ReplayAutopsyScreenWidget->SetSurvivalCounter(GS->ResolvedRound.Rules.RemainingRounds, GS->ResolvedRound.ArenaTheme);
        }
        InitializePlanningArenaFromGameState();
        ShowScreen(EAWScreen::ReplayAutopsy);
        if (AAWGameState* State = GetWorld()->GetGameState<AAWGameState>())
            if (State->ResolvedRound.Rules.Type == EAWMatchRuleType::Evacuation)
                SetStatus(FString::Printf(TEXT("EVACUATION // REACH %02d:%02d BEFORE AP RUNS OUT"),
                    State->ResolvedRound.Rules.ExtractionX, State->ResolvedRound.Rules.ExtractionY));
            else if (State->ResolvedRound.Rules.Type == EAWMatchRuleType::Recovery)
                SetStatus(TEXT("RECOVERY // RETRIEVE THE ARTIFACT"));
            else if (State->ResolvedRound.Rules.Type == EAWMatchRuleType::Efficiency)
                SetStatus(TEXT("EFFICIENCY // DEFEAT THE OPPONENT | CONSERVE AP"));
        break;
    case EAWMatchPhase::Simulation:
        if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
            PlanVisualization->ClearAllPlans();
        SetAudioContext(EAWAudioContext::Combat);
        if (ReplayAutopsyScreenWidget)
        {
            ReplayAutopsyScreenWidget->SetProgrammingMode(false, false);
            if (const AAWGameState* GS = GetWorld()->GetGameState<AAWGameState>())
                if (GS->ResolvedRound.Rules.Type == EAWMatchRuleType::Survival)
                    ReplayAutopsyScreenWidget->SetSurvivalCounter(GS->ResolvedRound.Rules.RemainingRounds, GS->ResolvedRound.ArenaTheme);
            if (AAWGameState *GS = GetWorld()->GetGameState<AAWGameState>())
            {
                const std::array<int32, 2> Health = GetRoundInitialHealth(GS->ResolvedRound);
                ReplayAutopsyScreenWidget->SetCombatantData(
                    0, ReplayAutopsyScreenWidget->GetProgrammingCommands(0), INDEX_NONE,
                    FString::Printf(TEXT("HP %d  |  AP %d  |  FACING SOUTH"), Health[0], GS->GetActionPoints(0)));
                ReplayAutopsyScreenWidget->SetCombatantData(
                    1, ReplayAutopsyScreenWidget->GetProgrammingCommands(1), INDEX_NONE,
                    FString::Printf(TEXT("HP %d  |  AP %d  |  FACING NORTH"), Health[1], GS->GetActionPoints(1)));
            }
        }
        PlayUISound(AWVisualAssets::SFX_MatchStart);
        ShowScreen(EAWScreen::ReplayAutopsy);
        break;
    case EAWMatchPhase::ReplayAutopsy:
        if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
            PlanVisualization->ClearAllPlans();
        SetAudioContext(EAWAudioContext::Replay);
        PlayUISound(AWVisualAssets::SFX_MatchEnd);
        OnResolvedRoundChanged();
        ShowScreen(EAWScreen::ReplayAutopsy);
        break;
    default:
        break;
    }
}

void UAWHUDWidget::OnResolvedRoundChanged()
{
    AAWGameState *GS = GetWorld() ? GetWorld()->GetGameState<AAWGameState>() : nullptr;
    if (!GS)
        return;
    if (GS->Phase == EAWMatchPhase::Programming)
    {
        InitializePlanningArenaFromGameState();
        return;
    }
    if (GS->Phase != EAWMatchPhase::ReplayAutopsy || !GS->ResolvedRound.IsReadyForReplay())
        return;

    InitializeReplayFromGameState();
    bMatchResultPending = GS->ResolvedRound.Outcome.bMatchEnded;
    if (GS->ResolvedRound.Rules.Type != EAWMatchRuleType::Classic)
    {
        OnReplaySetSpeed(0.5f);
        OnReplayPlay();
    }
    if (ReplayAutopsyScreenWidget)
    {
        const bool bCanAdvanceRound = CanAdvanceToNextRound(
            GS->Phase, GS->ResolvedRound.Outcome,
            GS->ResolvedRound.Commands0, GS->ResolvedRound.Commands1);
        ReplayAutopsyScreenWidget->SetProgrammingMode(false, bCanAdvanceRound);
        if (GS->ResolvedRound.Rules.Type == EAWMatchRuleType::Survival)
            ReplayAutopsyScreenWidget->SetSurvivalCounter(GS->ResolvedRound.Rules.RemainingRounds, GS->ResolvedRound.ArenaTheme);
    }
}

void UAWHUDWidget::ShowPendingMatchResult()
{
    AAWGameState *GS = GetWorld() ? GetWorld()->GetGameState<AAWGameState>() : nullptr;
    if (!bMatchResultPending || !GS || !MatchResultPopupWidget ||
        !CanRevealMatchResult(GS->Phase, GS->ResolvedRound.Outcome, true))
        return;

    if (GS->ResolvedRound.Outcome.EndReason == EAWMatchEndReason::Extraction && !bExtractionAnimationPlayed)
    {
        if (AAWArenaRenderer* Renderer = FindOrSpawnRenderer())
        {
            if (Renderer->BeginExtractionAnimation())
            {
                bExtractionAnimationPlayed = true;
                bExtractionAnimationPending = true;
                SetStatus(TEXT("EXTRACTION IN PROGRESS"));
                return;
            }
        }
        bExtractionAnimationPlayed = true;
    }
    bExtractionAnimationPending = false;
    bMatchResultPending = false;
    if (GS->ResolvedRound.Rules.Type == EAWMatchRuleType::Evacuation)
        SetStatus(GS->ResolvedRound.Outcome.WinnerSlot == 0 ? TEXT("EXTRACTION COMPLETE") : TEXT("EVACUATION FAILED"));
    int32 ViewerSlot = 0;
    if (APlayerController *PlayerController = GetWorld()->GetFirstPlayerController())
        if (AAWPlayerState *PlayerState = PlayerController->GetPlayerState<AAWPlayerState>())
            ViewerSlot = PlayerState->CommandSlot;
    const bool bLocalMultiplayer = GetWorld()->GetNetMode() == NM_Standalone && !bSinglePlayer;
    if (MatchResultScrim)
        MatchResultScrim->SetVisibility(ESlateVisibility::Visible);
    MatchResultPopupWidget->ShowResult(
        GS->ResolvedRound.Outcome.WinnerSlot, bLocalMultiplayer ? 0 : ViewerSlot,
        GS->ResolvedRound.Outcome.EndReason, bLocalMultiplayer);
    if (MatchResultPopupWidgetPlayerTwo)
    {
        if (bLocalMultiplayer)
            MatchResultPopupWidgetPlayerTwo->ShowResult(
                GS->ResolvedRound.Outcome.WinnerSlot, 1,
                GS->ResolvedRound.Outcome.EndReason, true);
        else
            MatchResultPopupWidgetPlayerTwo->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UAWHUDWidget::OnSubmissionResult(int32 SlotIndex, const FAWValidationResult &Result)
{
    if (ReplayAutopsyScreenWidget)
        ReplayAutopsyScreenWidget->ResolveProgrammingSubmission(SlotIndex, Result.bSuccess);
    if (!Result.bSuccess)
        if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
            PlanVisualization->ShowPlan(SlotIndex);
    SetStatus(Result.bSuccess
                  ? FString::Printf(TEXT("Slot %d submitted."), SlotIndex)
                  : FString::Printf(TEXT("Slot %d: %s"), SlotIndex, *Result.ErrorMessage),
              !Result.bSuccess);
}

void UAWHUDWidget::OnWithdrawalResult(int32 SlotIndex, const FAWValidationResult &Result)
{
    if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
    {
        if (Result.bSuccess)
            PlanVisualization->ShowPlan(SlotIndex);
        else
            PlanVisualization->HidePlan(SlotIndex);
    }
    SetStatus(Result.bSuccess
                  ? FString::Printf(TEXT("Slot %d returned to planning."), SlotIndex)
                  : FString::Printf(TEXT("Slot %d: %s"), SlotIndex, *Result.ErrorMessage),
              !Result.bSuccess);
}

void UAWHUDWidget::OnSubmitSlot(int32 SlotIndex)
{
    if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
        PlanVisualization->HidePlan(SlotIndex);
    if (AAWPlayerController *PlayerController = Cast<AAWPlayerController>(GetOwningPlayer()))
    {
        const TArray<EAWCommand> Commands = ReplayAutopsyScreenWidget
                                                ? ReplayAutopsyScreenWidget->GetProgrammingCommands(SlotIndex)
                                                : TArray<EAWCommand>();
        PlayerController->SubmitCommands(SlotIndex, Commands);
        return;
    }

    FAWValidationResult Result;
    Result.ErrorMessage = TEXT("Player controller unavailable.");
    OnSubmissionResult(SlotIndex, Result);
}

void UAWHUDWidget::OnReturnToPlanningSlot(int32 SlotIndex)
{
    if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
        PlanVisualization->ShowPlan(SlotIndex);
    if (AAWPlayerController *PlayerController = Cast<AAWPlayerController>(GetOwningPlayer()))
    {
        PlayerController->WithdrawCommands(SlotIndex);
        return;
    }

    FAWValidationResult Result;
    Result.ErrorMessage = TEXT("Player controller unavailable.");
    OnWithdrawalResult(SlotIndex, Result);
}

void UAWHUDWidget::OnProgrammingCommandsChanged(int32 SlotIndex)
{
    if (!ReplayAutopsyScreenWidget)
        return;

    UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem();
    AAWArenaRenderer *Renderer = FindOrSpawnRenderer();
    if (!PlanVisualization || !Renderer)
        return;
    PlanVisualization->SetRenderer(Renderer);

    const TArray<EAWCommand> Commands = ReplayAutopsyScreenWidget->GetProgrammingCommands(SlotIndex);
    if (Commands.IsEmpty())
    {
        PlanVisualization->ClearPlan(SlotIndex);
        return;
    }

    Automata::SimConfig Config;
    if (!BuildPlanningSimConfig(Config) || !PlanVisualization->UpdatePlan(SlotIndex, Commands, Config))
        SetStatus(TEXT("Failed to reconstruct the current plan."), true);
}

void UAWHUDWidget::OnSubmitP1() { OnSubmitSlot(0); }

void UAWHUDWidget::OnSubmitP2() { OnSubmitSlot(1); }

void UAWHUDWidget::OnNextRound()
{
    const AAWGameState *GS = GetWorld() ? GetWorld()->GetGameState<AAWGameState>() : nullptr;
    if (!GS || !CanAdvanceToNextRound(
                   GS->Phase, GS->ResolvedRound.Outcome,
                   GS->ResolvedRound.Commands0, GS->ResolvedRound.Commands1))
        return;

    bReplayPlaying = false;
    if (UAWGameSubsystem *Sub = GetSubsystem())
    {
        Sub->NextRound();
    }
}

void UAWHUDWidget::InitializePlanningArenaFromGameState()
{
    AAWGameState *GS = GetWorld() ? GetWorld()->GetGameState<AAWGameState>() : nullptr;
    if (!GS || GS->ResolvedRound.InitialArenaState.IsEmpty())
        return;

    Automata::RoundState ArenaState;
    if (!Automata::DecodeRoundState(
            GS->ResolvedRound.InitialArenaState.GetData(),
            GS->ResolvedRound.InitialArenaState.Num(), ArenaState))
    {
        SetStatus(TEXT("Failed to load the selected arena."), true);
        return;
    }

    if (ReplayAutopsyScreenWidget)
        for (int32 RobotIndex = 0; RobotIndex < 2; ++RobotIndex)
            ReplayAutopsyScreenWidget->SetProgrammingPlayerStats(
                RobotIndex, ArenaState.robotHP[RobotIndex], GS->GetActionPoints(RobotIndex));

    AAWArenaRenderer *Renderer = FindOrSpawnRenderer();
    if (!Renderer)
        return;

    Automata::SimConfig Config;
    Config.rules = GS->ResolvedRound.Rules;
    Config.gridWidth = ArenaState.gridWidth;
    Config.gridHeight = ArenaState.gridHeight;
    Config.initialState = ArenaState;
    TArray<Automata::CellType> Grid;
    Grid.Append(ArenaState.grid.data(), static_cast<int32>(ArenaState.grid.size()));
    Renderer->InitializeArena(Config, Grid, {}, GS->ResolvedRound.ArenaTheme);

    Automata::StepSnapshot Snapshot;
    Snapshot.step = INDEX_NONE;
    Snapshot.obstacleHealth = ArenaState.obstacleHealth;
    for (int32 RobotIndex = 0; RobotIndex < 2; ++RobotIndex)
    {
        Snapshot.robots[RobotIndex].x = ArenaState.robotX[RobotIndex];
        Snapshot.robots[RobotIndex].y = ArenaState.robotY[RobotIndex];
        Snapshot.robots[RobotIndex].facing = ArenaState.robotFacing[RobotIndex];
        Snapshot.robots[RobotIndex].cannonFacing = ArenaState.robotCannonFacing[RobotIndex];
        Snapshot.robots[RobotIndex].hp = ArenaState.robotHP[RobotIndex];
        Snapshot.robots[RobotIndex].actionPoints = GS->GetActionPoints(RobotIndex);
        Snapshot.robots[RobotIndex].effects = GS->GetEffects(RobotIndex);
    }
    Renderer->SetSnapshot(Snapshot);
    if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
        PlanVisualization->SetRenderer(Renderer);
}

bool UAWHUDWidget::BuildPlanningSimConfig(Automata::SimConfig &OutConfig) const
{
    const AAWGameState *GS = GetWorld() ? GetWorld()->GetGameState<AAWGameState>() : nullptr;
    if (!GS || GS->ResolvedRound.InitialArenaState.IsEmpty())
        return false;

    Automata::RoundState ArenaState;
    if (!Automata::DecodeRoundState(
            GS->ResolvedRound.InitialArenaState.GetData(),
            GS->ResolvedRound.InitialArenaState.Num(), ArenaState))
        return false;

    OutConfig = {};
    OutConfig.rules = GS->ResolvedRound.Rules;
    OutConfig.gridWidth = ArenaState.gridWidth;
    OutConfig.gridHeight = ArenaState.gridHeight;
    OutConfig.seed = static_cast<uint64>(GS->ResolvedRound.Seed);
    OutConfig.startingRobot = GS->ResolvedRound.StartingSlot;
    OutConfig.initialActionPoints = {GS->GetActionPoints(0), GS->GetActionPoints(1)};
    OutConfig.initialEffects = {GS->GetEffects(0), GS->GetEffects(1)};
    OutConfig.initialState = MoveTemp(ArenaState);
    return true;
}
