#include "AWHUDWidget.h"
#include "AWScreenWidget.h"
#include "AutomataWar/Audio/AWAudioSubsystem.h"
#include "AutomataWar/Game/AWGameState.h"
#include "AutomataWar/Visual/AWArenaRenderer.h"
#include "EngineUtils.h"

namespace
{
    const TCHAR *FacingName(Automata::Dir Direction)
    {
        static const TCHAR *Names[] = {TEXT("NORTH"), TEXT("EAST"), TEXT("SOUTH"), TEXT("WEST")};
        return Names[static_cast<int32>(Direction)];
    }
}

void UAWHUDWidget::NativeTick(const FGeometry &MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (bExtractionAnimationPending)
    {
        AAWArenaRenderer* Renderer = FindOrSpawnRenderer();
        if (!Renderer || !Renderer->IsExtractionAnimating())
            ShowPendingMatchResult();
        return;
    }

    if (CurrentScreen == EAWScreen::ReplayAutopsy && ReplayController.IsValid() && ReplayController->IsValid())
    {
        bool bReplayCompleted = false;
        if (bReplayPlaying)
        {
            ReplayAccumulator += InDeltaTime * ReplaySpeed;
            const double StepInterval = 1.0 / 10.0;
            while (ReplayAccumulator >= StepInterval)
            {
                ReplayAccumulator -= StepInterval;
                if (!ReplayController->StepForward())
                {
                    bReplayPlaying = false;
                    bReplayCompleted = true;
                    SetAudioContext(EAWAudioContext::Replay);
                    break;
                }
            }
            UpdateArenaFromReplay();
        }
        UpdateReplayUI();
        if (bReplayCompleted)
            ShowPendingMatchResult();
    }
}

void UAWHUDWidget::InitializeReplayFromGameState()
{
    UWorld *World = GetWorld();
    if (!World)
        return;
    AAWGameState *GS = World->GetGameState<AAWGameState>();
    if (!GS || !GS->ResolvedRound.IsReadyForReplay())
        return;

    if (!InitializeReplay(GS->ResolvedRound))
    {
        SetStatus(TEXT("Failed to reconstruct simulation for replay."), true);
    }
}

bool UAWHUDWidget::InitializeReplay(const FAWResolvedRound &Round)
{
    bReplayPlaying = false;
    SetAudioContext(EAWAudioContext::Replay);
    ReplayAccumulator = 0.0;
    LastProcessedReplayEventStep = INDEX_NONE;
    ReplaySpeed = .1f;
    bExtractionAnimationPlayed = false;
    bExtractionAnimationPending = false;

    ReplayArenaTheme = Round.ArenaTheme;
    ReplayController = MakeUnique<Automata::FAWReplayController>();
    if (!ReplayController->Initialize(MakeReplayData(Round)))
        return false;

    if (AAWArenaRenderer *Renderer = FindOrSpawnRenderer())
    {
        TArray<Automata::CellType> Grid;
        Grid.Reserve(ReplayController->GetGrid().size());
        for (auto c : ReplayController->GetGrid())
            Grid.Add(c);
        TArray<Automata::SimEvent> Events;
        for (const Automata::SimEvent &Event : ReplayController->GetEventsInRange(0, ReplayController->GetTotalSteps()))
            Events.Add(Event);
        Renderer->InitializeArena(ReplayController->GetConfig(), Grid, Events, Round.ArenaTheme);
    }

    UpdateArenaFromReplay();
    UpdateReplayUI();
    return true;
}

void UAWHUDWidget::UpdateReplayUI()
{
    if (!ReplayController.IsValid() || !ReplayController->IsValid())
        return;

    if (ReplayAutopsyScreenWidget)
    {
        ReplayAutopsyScreenWidget->SetTelemetry(ReplaySpeed, ReplayController->GetCurrentStep(), ReplayController->GetTotalSteps(), bReplayPlaying);
        const auto& Rules = ReplayController->GetConfig().rules;
        if (Rules.Type == EAWMatchRuleType::Survival)
        {
            const bool bCompleted = ReplayController->GetCurrentStep() >= ReplayController->GetTotalSteps() - 1
                && ReplayController->GetResult().finalHP[0] > 0;
            ReplayAutopsyScreenWidget->SetSurvivalCounter(Rules.RemainingRounds - (bCompleted ? 1 : 0), ReplayArenaTheme);
        }
    }

    const auto &Snap = ReplayController->GetCurrentSnapshot();
    AAWArenaRenderer *Renderer = FindOrSpawnRenderer();
    auto FormatDetails = [&](int32 Idx) -> FString
    {
        const auto &R = Snap.robots[Idx];
        const int32 Health = Renderer ? Renderer->GetPresentedRobotHealth(Idx) : R.hp;
        return FString::Printf(TEXT("HP %d | AP %d | XY %02d:%02d\nBODY %s | TURRET %s"),
                               Health, R.actionPoints, R.x, R.y, FacingName(R.facing), FacingName(R.cannonFacing));
    };
    if (ReplayAutopsyScreenWidget)
    {
        ReplayAutopsyScreenWidget->SetCombatantData(
            0, ReplayController->GetCommandsA(), Snap.robots[0].currentCommand, FormatDetails(0));
        ReplayAutopsyScreenWidget->SetCombatantData(
            1, ReplayController->GetCommandsB(), Snap.robots[1].currentCommand, FormatDetails(1));
    }
}

void UAWHUDWidget::UpdateArenaFromReplay()
{
    if (!ReplayController.IsValid() || !ReplayController->IsValid())
        return;

    AAWArenaRenderer *Renderer = FindOrSpawnRenderer();
    if (!Renderer)
        return;

    int32 Step = ReplayController->GetCurrentStep();
    const bool bRestarted = LastProcessedReplayEventStep == INDEX_NONE && Step == 0;
    const bool bMovedBackward = LastProcessedReplayEventStep != INDEX_NONE &&
                                Step < LastProcessedReplayEventStep;
    if (bRestarted || bMovedBackward)
    {
        if (Step > 0)
            Renderer->ResetDamagePresentation(ReplayController->GetSnapshot(Step - 1));
        else
            Renderer->ResetDamagePresentation();
    }
    Renderer->SetSnapshot(ReplayController->GetCurrentSnapshot());

    if (Step == LastProcessedReplayEventStep)
        return;
    LastProcessedReplayEventStep = Step;

    auto Events = ReplayController->GetEventsForStep(Step);
    TArray<Automata::SimEvent> UEEvents;
    for (const auto &E : Events)
        UEEvents.Add(E);
    Renderer->ProcessEvents(UEEvents, Step, Step);
    if (Step == ReplayController->GetTotalSteps() - 1)
        Renderer->SetFinalEffects(ReplayController->GetResult().finalEffects);
}

AAWArenaRenderer *UAWHUDWidget::FindOrSpawnRenderer()
{
    UWorld *World = GetWorld();
    if (!World)
        return nullptr;

    for (TActorIterator<AAWArenaRenderer> It(World); It; ++It)
    {
        return *It;
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return World->SpawnActor<AAWArenaRenderer>(AAWArenaRenderer::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

void UAWHUDWidget::OnReplayPlay()
{
    if (bExtractionAnimationPlayed) return;
    bReplayPlaying = true;
    ReplayAccumulator = 0.0;
    SetAudioContext(EAWAudioContext::Combat);
}

void UAWHUDWidget::OnReplayPause()
{
    bReplayPlaying = false;
    SetAudioContext(EAWAudioContext::Replay);
}

void UAWHUDWidget::OnReplayStep()
{
    if (bExtractionAnimationPlayed) return;
    if (ReplayController.IsValid() && ReplayController->IsValid())
    {
        const bool bAdvanced = ReplayController->StepForward();
        UpdateArenaFromReplay();
        UpdateReplayUI();
        if (!bAdvanced || ReplayController->GetCurrentStep() == ReplayController->GetTotalSteps() - 1)
            ShowPendingMatchResult();
    }
}

void UAWHUDWidget::OnReplayStepBack()
{
    if (bExtractionAnimationPlayed) return;
    if (ReplayController.IsValid() && ReplayController->IsValid())
    {
        ReplayController->StepBackward();
        UpdateArenaFromReplay();
        UpdateReplayUI();
    }
}

void UAWHUDWidget::OnReplaySetSpeed(float Speed)
{
    ReplaySpeed = Speed;
    if (ReplayAutopsyScreenWidget)
        ReplayAutopsyScreenWidget->SetSpeed(Speed);
}

void UAWHUDWidget::OnReplayStart()
{
    if (bExtractionAnimationPlayed) return;
    if (ReplayController.IsValid() && ReplayController->IsValid())
    {
        ReplayController->SeekToStep(0);
        LastProcessedReplayEventStep = INDEX_NONE;
        UpdateArenaFromReplay();
        UpdateReplayUI();
    }
}

void UAWHUDWidget::OnReplaySpeedQuarter() { OnReplaySetSpeed(0.25f); }

void UAWHUDWidget::OnReplaySpeedNormal() { OnReplaySetSpeed(1.f); }

void UAWHUDWidget::OnReplaySpeedDouble() { OnReplaySetSpeed(2.f); }

void UAWHUDWidget::OnReplaySpeedQuadruple() { OnReplaySetSpeed(4.f); }
