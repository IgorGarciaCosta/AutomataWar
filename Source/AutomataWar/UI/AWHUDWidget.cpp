#include "AWHUDWidget.h"
#include "AWScreenWidget.h"
#include "AWUITypes.h"
#include "AWUITheme.h"
#include "AutomataWar/Audio/AWAudioSubsystem.h"
#include "AutomataWar/Game/AWGameSubsystem.h"
#include "AutomataWar/Game/AWGameState.h"
#include "AutomataWar/Game/AWGameMode.h"
#include "AutomataWar/Game/AWPlayerState.h"
#include "AutomataWar/Game/AWReplayService.h"
#include "AutomataWar/Game/AWPlayerController.h"
#include "AutomataWar/Core/Replay/AutomataReplay.h"
#include "AutomataWar/Visual/AWArenaRenderer.h"
#include "AutomataWar/Visual/AWPlanVisualizationSubsystem.h"
#include "AutomataWar/Visual/AWVisualTypes.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/GameStateBase.h"
#include "EngineUtils.h"
#include "Sound/SoundBase.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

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

    const TCHAR *FacingName(Automata::Dir Direction)
    {
        static const TCHAR *Names[] = {TEXT("NORTH"), TEXT("EAST"), TEXT("SOUTH"), TEXT("WEST")};
        return Names[static_cast<int32>(Direction)];
    }
}

void UAWHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();
    AWUITheme::Apply(WidgetTree, AWUIColors::AccentCyan);

    UAWScreenWidget *Screens[] = {
        MainMenuScreenWidget, DifficultyScreenWidget, ArenaSelectionScreenWidget, ReplayAutopsyScreenWidget,
        ReplayBrowserScreenWidget, LanguageReferenceScreenWidget, MatchResultPopupWidget,
        MatchResultPopupWidgetPlayerTwo};
    for (UAWScreenWidget *Screen : Screens)
    {
        if (Screen)
            Screen->OnAction.AddUObject(this, &UAWHUDWidget::OnScreenAction);
    }
    if (ReplayAutopsyScreenWidget)
    {
        ReplayAutopsyScreenWidget->OnProgrammingCommandsChanged.RemoveAll(this);
        ReplayAutopsyScreenWidget->OnProgrammingCommandsChanged.AddUObject(
            this, &UAWHUDWidget::OnProgrammingCommandsChanged);
    }

    PopulateLanguageReference();

    if (UWorld *World = GetWorld())
    {
        if (AAWGameState *GS = World->GetGameState<AAWGameState>())
        {
            GS->OnPhaseChanged.AddDynamic(this, &UAWHUDWidget::OnPhaseChanged);
            GS->OnResolvedRoundChanged.AddDynamic(this, &UAWHUDWidget::OnResolvedRoundChanged);
        }
    }
    if (UAWGameSubsystem *Sub = GetSubsystem())
    {
        Sub->OnError.AddDynamic(this, &UAWHUDWidget::OnErrorReceived);
        Sub->OnNetworkError.AddDynamic(this, &UAWHUDWidget::OnErrorReceived);
        Sub->OnSessionsRefreshed.AddDynamic(this, &UAWHUDWidget::OnSessionsRefreshed);
    }
    if (AAWPlayerController *PlayerController = Cast<AAWPlayerController>(GetOwningPlayer()))
    {
        PlayerController->OnSubmissionResult.AddDynamic(this, &UAWHUDWidget::OnSubmissionResult);
        PlayerController->OnWithdrawalResult.AddDynamic(this, &UAWHUDWidget::OnWithdrawalResult);
    }
    ShowScreen(InitialScreen);
    RunCaptureMode();
}

void UAWHUDWidget::NativeDestruct()
{
    UAWScreenWidget *Screens[] = {
        MainMenuScreenWidget, DifficultyScreenWidget, ArenaSelectionScreenWidget, ReplayAutopsyScreenWidget,
        ReplayBrowserScreenWidget, LanguageReferenceScreenWidget, MatchResultPopupWidget,
        MatchResultPopupWidgetPlayerTwo};
    for (UAWScreenWidget *Screen : Screens)
    {
        if (Screen)
            Screen->OnAction.RemoveAll(this);
    }
    if (ReplayAutopsyScreenWidget)
        ReplayAutopsyScreenWidget->OnProgrammingCommandsChanged.RemoveAll(this);
    if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
        PlanVisualization->ClearAllPlans();

    if (UWorld *World = GetWorld())
    {
        if (AAWGameState *GS = World->GetGameState<AAWGameState>())
        {
            GS->OnPhaseChanged.RemoveDynamic(this, &UAWHUDWidget::OnPhaseChanged);
            GS->OnResolvedRoundChanged.RemoveDynamic(this, &UAWHUDWidget::OnResolvedRoundChanged);
        }
    }
    if (UAWGameSubsystem *Sub = GetSubsystem())
    {
        Sub->OnError.RemoveDynamic(this, &UAWHUDWidget::OnErrorReceived);
        Sub->OnNetworkError.RemoveDynamic(this, &UAWHUDWidget::OnErrorReceived);
        Sub->OnSessionsRefreshed.RemoveDynamic(this, &UAWHUDWidget::OnSessionsRefreshed);
    }
    if (AAWPlayerController *PlayerController = Cast<AAWPlayerController>(GetOwningPlayer()))
    {
        PlayerController->OnSubmissionResult.RemoveDynamic(this, &UAWHUDWidget::OnSubmissionResult);
        PlayerController->OnWithdrawalResult.RemoveDynamic(this, &UAWHUDWidget::OnWithdrawalResult);
    }
    Super::NativeDestruct();
}

void UAWHUDWidget::NativeTick(const FGeometry &MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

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

int32 UAWHUDWidget::NativePaint(const FPaintArgs &Args, const FGeometry &AllottedGeometry,
    const FSlateRect &MyCullingRect, FSlateWindowElementList &OutDrawElements,
    int32 LayerId, const FWidgetStyle &InWidgetStyle, bool bParentEnabled) const
{
    const int32 Top = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements,
        LayerId, InWidgetStyle, bParentEnabled) + 1;
    const FVector2D Size = AllottedGeometry.GetLocalSize();
    const FSlateBrush *Brush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    const bool bArena = CurrentScreen == EAWScreen::ReplayAutopsy;
    auto Box = [&](float X, float Y, float W, float H, FLinearColor Tint)
    {
        FSlateDrawElement::MakeBox(OutDrawElements, Top,
            AllottedGeometry.ToPaintGeometry(FVector2D(W,H), FSlateLayoutTransform(FVector2D(X,Y))),
            Brush, ESlateDrawEffect::None, Tint);
    };
    // No extra hit-test layer, movement or flashing: only understated CRT scanlines.
    for (float Y = 1.f; Y < Size.Y; Y += 6.f)
        Box(0.f, Y, Size.X, 1.f, FLinearColor(0.f, 0.f, 0.f, bArena ? 0.025f : 0.055f));
    FLinearColor Edge = AWUIColors::AccentCyan;
    Edge.A = 0.68f;
    FLinearColor Rose = AWUIColors::AccentMagenta;
    Rose.A = 0.8f;
    // Segmented hardware accents on the bezel, outside the menu interaction area.
    const float RailY = Size.Y - 10.f;
    for (int32 I = 0; I < 6; ++I)
        Box(38.f + I*16.f, RailY, 10.f, 2.f, I < 3 ? Edge : Rose);
    for (int32 I = 0; I < 6; ++I)
        Box(Size.X-134.f + I*16.f, 8.f, 10.f, 2.f, I < 3 ? Rose : Edge);
    const float Inset = 7.f, L = 22.f;
    for (const float X : {Inset, static_cast<float>(Size.X)-Inset-L})
        for (const float Y : {Inset, static_cast<float>(Size.Y)-Inset-1.f})
            Box(X, Y, L, 1.f, Edge);
    for (const float X : {Inset, static_cast<float>(Size.X)-Inset-1.f})
        for (const float Y : {Inset, static_cast<float>(Size.Y)-Inset-L})
            Box(X, Y, 1.f, L, Edge);
    return Top;
}

int32 UAWHUDWidget::GetScreenCount() const
{
    return ScreenSwitcher ? ScreenSwitcher->GetNumWidgets() : 0;
}

int32 UAWHUDWidget::GetActiveScreenIndex() const
{
    return ScreenSwitcher ? ScreenSwitcher->GetActiveWidgetIndex() : -1;
}

void UAWHUDWidget::SetArenaRenderTarget(UTextureRenderTarget2D *RenderTarget)
{
    if (ReplayAutopsyScreenWidget)
        ReplayAutopsyScreenWidget->SetArenaRenderTarget(RenderTarget);
}

void UAWHUDWidget::SetAudioContext(EAWAudioContext Context) const
{
    if (UGameInstance *GameInstance = GetGameInstance())
        if (UAWAudioSubsystem *AudioSubsystem = GameInstance->GetSubsystem<UAWAudioSubsystem>())
            AudioSubsystem->SetContext(Context);
}

UAWGameSubsystem *UAWHUDWidget::GetSubsystem() const
{
    if (UGameInstance *GI = GetGameInstance())
    {
        return GI->GetSubsystem<UAWGameSubsystem>();
    }
    return nullptr;
}

UAWPlanVisualizationSubsystem *UAWHUDWidget::GetPlanVisualizationSubsystem() const
{
    return GetWorld() ? GetWorld()->GetSubsystem<UAWPlanVisualizationSubsystem>() : nullptr;
}

void UAWHUDWidget::ShowScreen(EAWScreen Screen)
{
    CurrentScreen = Screen;
    switch (Screen)
    {
    case EAWScreen::MainMenu:
    case EAWScreen::Difficulty:
    case EAWScreen::ArenaSelection:
        SetAudioContext(EAWAudioContext::Frontend);
        break;
    case EAWScreen::ReplayBrowser:
    case EAWScreen::LanguageReference:
        SetAudioContext(EAWAudioContext::Terminal);
        break;
    default:
        break;
    }
    if (ScreenSwitcher)
    {
        ScreenSwitcher->SetActiveWidgetIndex(static_cast<int32>(Screen));
    }
    if (Screen == EAWScreen::MainMenu && MainMenuScreenWidget)
    {
        MainMenuScreenWidget->PlayTitleAnimation();
        SetStatus(TEXT("AW-80 // SYSTEM ONLINE | AUTONOMOUS UNITS READY"));
    }
    if (Screen == EAWScreen::ReplayAutopsy && StatusText && StatusText->GetText().ToString().StartsWith(TEXT("AW-80")))
        SetStatus(TEXT("LINK ACTIVE // TACTICAL DATA FEED"));
    if (Screen != EAWScreen::ReplayAutopsy)
    {
        if (MatchResultScrim)
            MatchResultScrim->SetVisibility(ESlateVisibility::Collapsed);
        if (MatchResultPopupWidget)
            MatchResultPopupWidget->SetVisibility(ESlateVisibility::Collapsed);
        if (MatchResultPopupWidgetPlayerTwo)
            MatchResultPopupWidgetPlayerTwo->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UAWHUDWidget::OnScreenAction(EAWUIAction Action)
{
    switch (Action)
    {
    case EAWUIAction::SinglePlayer:
        OnSinglePlayerNav();
        break;
    case EAWUIAction::DifficultyEasy:
        OnDifficultySelected(EAWDifficulty::Easy);
        break;
    case EAWUIAction::DifficultyNormal:
        OnDifficultySelected(EAWDifficulty::Normal);
        break;
    case EAWUIAction::DifficultyHard:
        OnDifficultySelected(EAWDifficulty::Hard);
        break;
    case EAWUIAction::ArenaStart:
        if (ArenaSelectionScreenWidget)
        {
            PendingTheme = ArenaSelectionScreenWidget->GetTheme();
            OnStartMatch(ArenaSelectionScreenWidget->GetArenaSize());
        }
        break;
    case EAWUIAction::BackToDifficulty:
        ShowScreen(EAWScreen::Difficulty);
        break;
    case EAWUIAction::LocalMatch:
        OnLocalMatch();
        break;
    case EAWUIAction::HostLAN:
        OnHostLAN();
        break;
    case EAWUIAction::FindLAN:
        OnFindLAN();
        break;
    case EAWUIAction::JoinSession:
        OnJoinSelectedSession();
        break;
    case EAWUIAction::JoinIP:
        OnJoinIP();
        break;
    case EAWUIAction::OpenReplayBrowser:
        OnReplayBrowserNav();
        break;
    case EAWUIAction::OpenLanguageReference:
        OnLanguageRef();
        break;
    case EAWUIAction::Quit:
        OnQuit();
        break;
    case EAWUIAction::BackToMainMenu:
        OnBackToMainMenu();
        break;
    case EAWUIAction::SubmitP1:
        OnSubmitP1();
        break;
    case EAWUIAction::SubmitP2:
        OnSubmitP2();
        break;
    case EAWUIAction::ReturnToPlanningP1:
        OnReturnToPlanningSlot(0);
        break;
    case EAWUIAction::ReturnToPlanningP2:
        OnReturnToPlanningSlot(1);
        break;
    case EAWUIAction::ReplayStart:
        OnReplayStart();
        break;
    case EAWUIAction::ReplayBack:
        OnReplayStepBack();
        break;
    case EAWUIAction::ReplayPause:
        OnReplayPause();
        break;
    case EAWUIAction::ReplayPlay:
        OnReplayPlay();
        break;
    case EAWUIAction::ReplayStep:
        OnReplayStep();
        break;
    case EAWUIAction::ReplaySpeedQuarter:
        OnReplaySpeedQuarter();
        break;
    case EAWUIAction::ReplaySpeedNormal:
        OnReplaySpeedNormal();
        break;
    case EAWUIAction::ReplaySpeedDouble:
        OnReplaySpeedDouble();
        break;
    case EAWUIAction::ReplaySpeedQuadruple:
        OnReplaySpeedQuadruple();
        break;
    case EAWUIAction::NextRound:
        OnNextRound();
        break;
    case EAWUIAction::ReplayRefresh:
        OnReplayRefresh();
        break;
    case EAWUIAction::ReplaySave:
        OnReplaySave();
        break;
    case EAWUIAction::ReplayLoad:
        OnReplayLoadSelected();
        break;
    case EAWUIAction::ReplayExport:
        OnReplayExportSelected();
        break;
    case EAWUIAction::ReplayImport:
        OnReplayImport();
        break;
    }
}

void UAWHUDWidget::OnPhaseChanged(EAWMatchPhase NewPhase)
{
    switch (NewPhase)
    {
    case EAWMatchPhase::Programming:
        bReplayPlaying = false;
        bMatchResultPending = false;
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
        }
        InitializePlanningArenaFromGameState();
        ShowScreen(EAWScreen::ReplayAutopsy);
        break;
    case EAWMatchPhase::Simulation:
        if (UAWPlanVisualizationSubsystem *PlanVisualization = GetPlanVisualizationSubsystem())
            PlanVisualization->ClearAllPlans();
        SetAudioContext(EAWAudioContext::Combat);
        if (ReplayAutopsyScreenWidget)
        {
            ReplayAutopsyScreenWidget->SetProgrammingMode(false, false);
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
    if (ReplayAutopsyScreenWidget)
    {
        const bool bCanAdvanceRound = CanAdvanceToNextRound(
            GS->Phase, GS->ResolvedRound.Outcome,
            GS->ResolvedRound.Commands0, GS->ResolvedRound.Commands1);
        ReplayAutopsyScreenWidget->SetProgrammingMode(false, bCanAdvanceRound);
    }
}

void UAWHUDWidget::ShowPendingMatchResult()
{
    AAWGameState *GS = GetWorld() ? GetWorld()->GetGameState<AAWGameState>() : nullptr;
    if (!bMatchResultPending || !GS || !MatchResultPopupWidget ||
        !CanRevealMatchResult(GS->Phase, GS->ResolvedRound.Outcome, true))
        return;

    bMatchResultPending = false;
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

void UAWHUDWidget::OnErrorReceived(const FString &Message)
{
    SetStatus(Message, true);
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

void UAWHUDWidget::OnSessionsRefreshed()
{
    RefreshSessionList();
}

void UAWHUDWidget::SetStatus(const FString &Msg, bool bError)
{
    if (StatusText)
    {
        StatusText->SetText(FText::FromString(Msg));
        StatusText->SetColorAndOpacity(FSlateColor(bError ? AWUIColors::ErrorRed : AWUIColors::SuccessGreen));
    }
    if (bError)
        PlayUISound(AWUIAssets::SFX_UIError);
}

void UAWHUDWidget::PlayUISound(const TCHAR *AssetPath) const
{
    if (USoundBase *Sound = LoadObject<USoundBase>(nullptr, AssetPath))
    {
        UGameplayStatics::PlaySound2D(this, Sound, 0.78f, 0.96f);
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Actions
// ═══════════════════════════════════════════════════════════════════════════════

void UAWHUDWidget::OnLocalMatch()
{
    bSinglePlayer = false;
    ShowScreen(EAWScreen::Difficulty);
}

void UAWHUDWidget::OnSinglePlayerNav()
{
    bSinglePlayer = true;
    ShowScreen(EAWScreen::Difficulty);
}

void UAWHUDWidget::OnDifficultySelected(EAWDifficulty Difficulty)
{
    PendingDifficulty = Difficulty;
    ShowScreen(EAWScreen::ArenaSelection);
}

void UAWHUDWidget::OnStartMatch(EAWArenaSize ArenaSize)
{
    if (UAWGameSubsystem *Sub = GetSubsystem())
    {
        if (bSinglePlayer)
            Sub->StartSinglePlayerMatch(PendingDifficulty, ArenaSize, PendingTheme);
        else
            Sub->StartLocalMatch(PendingDifficulty, ArenaSize, PendingTheme);
    }
}

void UAWHUDWidget::StartLocalMatch(EAWDifficulty Difficulty, EAWArenaSize ArenaSize)
{
    bSinglePlayer = false;
    if (UAWGameSubsystem *Sub = GetSubsystem())
        Sub->StartLocalMatch(Difficulty, ArenaSize, PendingTheme);
}

void UAWHUDWidget::OnHostLAN()
{
    if (UAWGameSubsystem *Sub = GetSubsystem())
    {
        Sub->HostSession(TEXT("AutomataWar"));
    }
    SetStatus(TEXT("Hosting LAN session..."));
}

void UAWHUDWidget::OnFindLAN()
{
    if (UAWGameSubsystem *Sub = GetSubsystem())
    {
        Sub->RefreshSessions();
        SetStatus(TEXT("Searching for LAN sessions..."));
    }
}

void UAWHUDWidget::RefreshSessionList()
{
    if (!MainMenuScreenWidget)
        return;

    MainMenuScreenWidget->ResetSessions();
    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    const TArray<FAWSessionInfo> Sessions = Sub->GetSessionList();
    for (const FAWSessionInfo &Session : Sessions)
    {
        const FString Label = FString::Printf(TEXT("%s | %s | %d/%d | %d ms"), *Session.SessionName,
                                              *Session.HostName, Session.CurrentPlayers, Session.MaxPlayers, Session.PingMs);
        MainMenuScreenWidget->AddSession(Label);
    }
    if (Sessions.IsEmpty())
        SetStatus(TEXT("No LAN sessions found."), true);
    else
        MainMenuScreenWidget->SelectFirstSession();
}

void UAWHUDWidget::OnJoinSelectedSession()
{
    const int32 SessionIndex = MainMenuScreenWidget ? MainMenuScreenWidget->GetSelectedSessionIndex() : INDEX_NONE;
    if (SessionIndex == INDEX_NONE)
    {
        SetStatus(TEXT("Select a LAN session first."), true);
        return;
    }

    if (UAWGameSubsystem *Sub = GetSubsystem())
    {
        Sub->JoinSessionByIndex(SessionIndex);
        SetStatus(TEXT("Joining LAN session..."));
    }
}

void UAWHUDWidget::OnJoinIP()
{
    const FString IP = MainMenuScreenWidget ? MainMenuScreenWidget->GetJoinIPAddress() : FString();
    if (IP.IsEmpty())
    {
        SetStatus(TEXT("Enter an IP address."), true);
        return;
    }
    if (UAWGameSubsystem *Sub = GetSubsystem())
    {
        Sub->JoinByIP(IP);
    }
    SetStatus(FString::Printf(TEXT("Joining %s..."), *IP));
}

void UAWHUDWidget::OnReplayBrowserNav()
{
    RefreshReplayList();
    ShowScreen(EAWScreen::ReplayBrowser);
}

void UAWHUDWidget::OnLanguageRef() { ShowScreen(EAWScreen::LanguageReference); }

void UAWHUDWidget::OnBackToMainMenu() { ShowScreen(EAWScreen::MainMenu); }

void UAWHUDWidget::OnQuit()
{
    if (UWorld *World = GetWorld())
    {
        if (APlayerController *PC = World->GetFirstPlayerController())
        {
            UKismetSystemLibrary::QuitGame(World, PC, EQuitPreference::Quit, false);
        }
    }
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

// ═══════════════════════════════════════════════════════════════════════════════
// Replay Debugger
// ═══════════════════════════════════════════════════════════════════════════════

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
    OutConfig.gridWidth = ArenaState.gridWidth;
    OutConfig.gridHeight = ArenaState.gridHeight;
    OutConfig.seed = static_cast<uint64>(GS->ResolvedRound.Seed);
    OutConfig.startingRobot = GS->ResolvedRound.StartingSlot;
    OutConfig.initialActionPoints = {GS->GetActionPoints(0), GS->GetActionPoints(1)};
    OutConfig.initialEffects = {GS->GetEffects(0), GS->GetEffects(1)};
    OutConfig.initialState = MoveTemp(ArenaState);
    return true;
}

bool UAWHUDWidget::InitializeReplay(const FAWResolvedRound &Round)
{
    bReplayPlaying = false;
    SetAudioContext(EAWAudioContext::Replay);
    ReplayAccumulator = 0.0;
    LastProcessedReplayEventStep = INDEX_NONE;
    ReplaySpeed = .1f;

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
        ReplayAutopsyScreenWidget->SetTelemetry(ReplaySpeed, ReplayController->GetCurrentStep(), ReplayController->GetTotalSteps(), bReplayPlaying);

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

// ═══════════════════════════════════════════════════════════════════════════════
// Replay Browser Actions
// ═══════════════════════════════════════════════════════════════════════════════

void UAWHUDWidget::RefreshReplayList()
{
    if (!ReplayBrowserScreenWidget)
        return;

    ReplayBrowserScreenWidget->ResetReplays();
    ReplayFilenames.Reset();

    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    TArray<FAWReplayInfo> Replays = Sub->GetReplayList();
    for (const FAWReplayInfo &Info : Replays)
    {
        FString Label = FString::Printf(TEXT("%s (%d bytes)"), *Info.Filename, Info.FileSizeBytes);
        ReplayBrowserScreenWidget->AddReplay(Label);
        ReplayFilenames.Add(Info.Filename);
    }

    if (Replays.IsEmpty())
        ReplayBrowserScreenWidget->SetStatus(TEXT("No replays found in Saved/Replays/"));
    else
        ReplayBrowserScreenWidget->SelectFirstReplay();
}

void UAWHUDWidget::OnReplayLoad(const FString &Filename)
{
    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    FAWResolvedRound Round;
    FString Error;
    if (!Sub->LoadReplay(Filename, Round, Error))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(Error);
        return;
    }

    if (!InitializeReplay(Round))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Failed to resimulate replay."));
        return;
    }
    if (ReplayAutopsyScreenWidget)
        ReplayAutopsyScreenWidget->SetProgrammingMode(false, false);
    ShowScreen(EAWScreen::ReplayAutopsy);
}

void UAWHUDWidget::OnReplaySave()
{
    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    FString Filename = FString::Printf(TEXT("replay_%s"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    if (Sub->SaveReplay(Filename))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(FString::Printf(TEXT("Saved: %s"), *Filename));
        RefreshReplayList();
    }
    else
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Save failed (not in ReplayAutopsy phase?)."));
    }
}

void UAWHUDWidget::OnReplayExport(const FString &Filename)
{
    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    FString Base64;
    if (Sub->ExportReplayBase64(Filename, Base64))
    {
        if (ReplayBrowserScreenWidget)
        {
            ReplayBrowserScreenWidget->SetExportData(Base64);
            ReplayBrowserScreenWidget->SetStatus(TEXT("Exported to field above."));
        }
    }
    else
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Export failed."));
    }
}

void UAWHUDWidget::OnReplayImport()
{
    const FString Base64 = ReplayBrowserScreenWidget ? ReplayBrowserScreenWidget->GetImportData() : FString();
    if (Base64.IsEmpty())
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Paste base64 data first."));
        return;
    }

    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    FString Filename = FString::Printf(TEXT("imported_%s"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    FString Error;
    if (Sub->ImportReplayBase64(Base64, Filename, Error))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(FString::Printf(TEXT("Imported: %s"), *Filename));
        RefreshReplayList();
    }
    else
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(Error);
    }
}

void UAWHUDWidget::OnReplayLoadSelected()
{
    const int32 ReplayIndex = ReplayBrowserScreenWidget ? ReplayBrowserScreenWidget->GetSelectedReplayIndex() : INDEX_NONE;
    if (!ReplayFilenames.IsValidIndex(ReplayIndex))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Select a replay first."));
        return;
    }
    OnReplayLoad(ReplayFilenames[ReplayIndex]);
}

void UAWHUDWidget::OnReplayExportSelected()
{
    const int32 ReplayIndex = ReplayBrowserScreenWidget ? ReplayBrowserScreenWidget->GetSelectedReplayIndex() : INDEX_NONE;
    if (!ReplayFilenames.IsValidIndex(ReplayIndex))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Select a replay first."));
        return;
    }
    OnReplayExport(ReplayFilenames[ReplayIndex]);
}

void UAWHUDWidget::OnReplayRefresh() { RefreshReplayList(); }

void UAWHUDWidget::PopulateLanguageReference()
{
    if (!LanguageReferenceScreenWidget)
        return;

    const FString Reference = TEXT(
        "AVAILABLE COMMANDS\n\n"
        "MOVE        10 AP  |  Move one cell in the direction the tank is facing.\n\n"
        "FIRE        20 AP  |  Fire in a straight line from the tank's cannon.\n\n"
        "TURN LEFT    5 AP  |  Rotate 90 degrees left from the tank's point of view.\n\n"
        "TURN RIGHT   5 AP  |  Rotate 90 degrees right from the tank's point of view.\n\n"
        "CANNON LEFT  5 AP  |  Rotate only the cannon 90 degrees left.\n\n"
        "CANNON RIGHT 5 AP  |  Rotate only the cannon 90 degrees right.\n\n"
        "WAIT         0 AP  |  Hold position for one command step.\n\n"
        "CHARGE SHIELD 20 AP  |  Reduce the next incoming hit by 50%.\n\n"
        "ACCELERATE  30 AP  |  Make the next move cross up to two cells.\n");
    LanguageReferenceScreenWidget->SetReference(Reference);
}
