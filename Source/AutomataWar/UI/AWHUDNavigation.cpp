#include "AWHUDWidget.h"
#include "AWScreenWidget.h"
#include "AutomataWar/Audio/AWAudioSubsystem.h"
#include "AutomataWar/Game/AWGameSubsystem.h"
#include "AutomataWar/Visual/AWArenaRenderer.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Kismet/KismetSystemLibrary.h"

void UAWHUDWidget::ShowScreen(EAWScreen Screen)
{
    CurrentScreen = Screen;
    if (Screen == EAWScreen::Difficulty && DifficultyScreenWidget)
        DifficultyScreenWidget->SetMatchMode(bSinglePlayer);
    switch (Screen)
    {
    case EAWScreen::MainMenu:
    case EAWScreen::Difficulty:
    case EAWScreen::Challenges:
    case EAWScreen::OnlineMultiplayer:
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
    case EAWUIAction::OpenChallenges:
        PendingRule = EAWMatchRuleType::Classic;
        ShowScreen(EAWScreen::Challenges);
        break;
    case EAWUIAction::StartEvacuation:
    case EAWUIAction::StartSurvival:
    case EAWUIAction::StartRecovery:
    case EAWUIAction::StartEfficiency:
        switch (Action)
        {
        case EAWUIAction::StartSurvival: PendingRule = EAWMatchRuleType::Survival; break;
        case EAWUIAction::StartRecovery: PendingRule = EAWMatchRuleType::Recovery; break;
        case EAWUIAction::StartEfficiency: PendingRule = EAWMatchRuleType::Efficiency; break;
        default: PendingRule = EAWMatchRuleType::Evacuation; break;
        }
        bSinglePlayer = true;
        PendingDifficulty = EAWDifficulty::Normal;
        ShowScreen(EAWScreen::ArenaSelection);
        break;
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
        ShowScreen(PendingRule != EAWMatchRuleType::Classic ? EAWScreen::Challenges : EAWScreen::Difficulty);
        break;
    case EAWUIAction::LocalMatch:
        OnLocalMatch();
        break;
    case EAWUIAction::OpenOnlineMultiplayer:
        ShowScreen(EAWScreen::OnlineMultiplayer);
        SetStatus(TEXT("NETWORK LINK // LAN OR DIRECT IP"));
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

void UAWHUDWidget::OnLocalMatch()
{
    PendingRule = EAWMatchRuleType::Classic;
    bSinglePlayer = false;
    ShowScreen(EAWScreen::Difficulty);
}

void UAWHUDWidget::OnSinglePlayerNav()
{
    PendingRule = EAWMatchRuleType::Classic;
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
        if (PendingRule == EAWMatchRuleType::Evacuation)
            Sub->StartEvacuationMatch(ArenaSize, PendingTheme);
        else if (PendingRule == EAWMatchRuleType::Survival)
            Sub->StartSurvivalMatch(ArenaSize, PendingTheme);
        else if (PendingRule == EAWMatchRuleType::Recovery)
            Sub->StartRecoveryMatch(ArenaSize, PendingTheme);
        else if (PendingRule == EAWMatchRuleType::Efficiency)
            Sub->StartEfficiencyMatch(ArenaSize, PendingTheme);
        else if (bSinglePlayer)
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
        SetStatus(TEXT("Searching for LAN sessions..."));
        Sub->RefreshSessions();
    }
}

void UAWHUDWidget::OnSessionsRefreshed()
{
    RefreshSessionList();
}

void UAWHUDWidget::RefreshSessionList()
{
    if (!OnlineMultiplayerScreenWidget)
        return;

    OnlineMultiplayerScreenWidget->ResetSessions();
    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    const TArray<FAWSessionInfo> Sessions = Sub->GetSessionList();
    for (const FAWSessionInfo &Session : Sessions)
    {
        const FString Label = FString::Printf(TEXT("%s | %s | %d/%d | %d ms"), *Session.SessionName,
                                              *Session.HostName, Session.CurrentPlayers, Session.MaxPlayers, Session.PingMs);
        OnlineMultiplayerScreenWidget->AddSession(Label);
    }
    if (!Sessions.IsEmpty())
        OnlineMultiplayerScreenWidget->SelectFirstSession();
    if (GetCurrentScreen() == EAWScreen::OnlineMultiplayer)
        SetStatus(Sessions.IsEmpty() ? TEXT("No LAN sessions found.") :
            FString::Printf(TEXT("%d LAN session(s) found."), Sessions.Num()), Sessions.IsEmpty());
}

void UAWHUDWidget::OnJoinSelectedSession()
{
    const int32 SessionIndex = OnlineMultiplayerScreenWidget ? OnlineMultiplayerScreenWidget->GetSelectedSessionIndex() : INDEX_NONE;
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
    const FString IP = OnlineMultiplayerScreenWidget ? OnlineMultiplayerScreenWidget->GetJoinIPAddress() : FString();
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

void UAWHUDWidget::OnBackToMainMenu()
{
    bExtractionAnimationPending = false;
    bExtractionAnimationPlayed = false;
    bMatchResultPending = false;
    bReplayPlaying = false;
    if (AAWArenaRenderer* Renderer = FindOrSpawnRenderer())
        Renderer->ClearExtraction();
    ShowScreen(EAWScreen::MainMenu);
}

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
