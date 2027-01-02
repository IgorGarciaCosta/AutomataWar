/**
 * @file AWHUDCapture.cpp
 * @brief Non-shipping command-line driver for deterministic presentation captures.
 */

#include "AWHUDWidget.h"

#if !UE_BUILD_SHIPPING

#include "AWScreenWidget.h"
#include "AutomataWar/Game/AWPlayerController.h"
#include "AutomataWar/Game/AWGameState.h"
#include "AutomataWar/Visual/AWArenaRenderer.h"
#include "AutomataWar/Visual/AWItem.h"
#include "AutomataWar/Visual/AWVisualTypes.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"

void UAWHUDWidget::RunCaptureMode()
{
    FString CaptureMode;
    if (!FParse::Value(FCommandLine::Get(), TEXT("AutomataCapture="), CaptureMode))
        return;

    float ScreenshotDelay = 1.f;
    FParse::Value(FCommandLine::Get(), TEXT("AutomataCaptureDelay="), ScreenshotDelay);
    if (CaptureMode.Equals(TEXT("OnlineMultiplayer"), ESearchCase::IgnoreCase) ||
        CaptureMode.Equals(TEXT("OnlineMultiplayerBack"), ESearchCase::IgnoreCase))
    {
        if (MainMenuScreenWidget)
            if (UButton* Button = Cast<UButton>(MainMenuScreenWidget->GetWidgetFromName(TEXT("OnlineMultiplayerButton"))))
                Button->OnClicked.Broadcast();
        ensure(GetCurrentScreen() == EAWScreen::OnlineMultiplayer);
        if (CaptureMode.Equals(TEXT("OnlineMultiplayerBack"), ESearchCase::IgnoreCase) && OnlineMultiplayerScreenWidget)
        {
            if (UButton* Button = Cast<UButton>(OnlineMultiplayerScreenWidget->GetWidgetFromName(TEXT("OnlineBackButton"))))
                Button->OnClicked.Broadcast();
            ensure(GetCurrentScreen() == EAWScreen::MainMenu);
        }
    }
    else if (CaptureMode.Equals(TEXT("Programming"), ESearchCase::IgnoreCase))
    {
        StartLocalMatch();
    }
    else if (CaptureMode.Equals(TEXT("ProgrammingCompact"), ESearchCase::IgnoreCase))
    {
        StartLocalMatch(EAWDifficulty::Normal, EAWArenaSize::Compact);
    }
    else if (CaptureMode.Equals(TEXT("ProgrammingExpanded"), ESearchCase::IgnoreCase))
    {
        bSinglePlayer = true;
        PendingDifficulty = EAWDifficulty::Normal;
        OnStartMatch(EAWArenaSize::Expanded);
    }
    else if (CaptureMode.StartsWith(TEXT("Theme"), ESearchCase::IgnoreCase))
    {
        OnLocalMatch();
        OnDifficultySelected(EAWDifficulty::Normal);
        if (ArenaSelectionScreenWidget)
        {
            const TCHAR* SizeButton = CaptureMode.Contains(TEXT("Compact")) ? TEXT("ArenaCompactButton") :
                CaptureMode.Contains(TEXT("Expanded")) ? TEXT("ArenaExpandedButton") : TEXT("ArenaStandardButton");
            const TCHAR* ThemeButton = CaptureMode.Contains(TEXT("Holographic")) ? TEXT("ArenaHolographicButton") :
                CaptureMode.Contains(TEXT("Arcade")) ? TEXT("ArenaArcadeButton") : TEXT("ArenaIndustrialButton");
            const auto ClickSelector = [this](const TCHAR* Name)
            {
                UButton* Button = Cast<UButton>(ArenaSelectionScreenWidget->GetWidgetFromName(Name));
                if (ensure(Button))
                    Button->OnClicked.Broadcast();
            };
            ClickSelector(SizeButton);
            ClickSelector(ThemeButton);
            if (!CaptureMode.Contains(TEXT("Selection")))
                ClickSelector(TEXT("ArenaStartButton"));
        }
    }
    else if (CaptureMode.StartsWith(TEXT("Challenges"), ESearchCase::IgnoreCase))
    {
        if (MainMenuScreenWidget)
            if (UButton* Button = Cast<UButton>(MainMenuScreenWidget->GetWidgetFromName(TEXT("ChallengesButton"))))
                Button->OnClicked.Broadcast();
        if (ChallengeSelectionScreenWidget && CaptureMode.Equals(TEXT("ChallengesSelected"), ESearchCase::IgnoreCase))
            if (UButton* Button = Cast<UButton>(ChallengeSelectionScreenWidget->GetWidgetFromName(TEXT("ChallengeRecoveryButton"))))
                Button->OnClicked.Broadcast();
        ensure(GetCurrentScreen() == EAWScreen::Challenges);
    }
    else if (CaptureMode.StartsWith(TEXT("Efficiency"), ESearchCase::IgnoreCase))
    {
        OnScreenAction(EAWUIAction::OpenChallenges);
        const TCHAR* Name = TEXT("ChallengeEfficiencyButton");
        if (ChallengeSelectionScreenWidget)
            if (UButton* Button = Cast<UButton>(ChallengeSelectionScreenWidget->GetWidgetFromName(Name)))
                Button->OnClicked.Broadcast();
        if (ArenaSelectionScreenWidget)
        {
            ArenaSelectionScreenWidget->SelectSize(EAWArenaSize::Compact);
            ArenaSelectionScreenWidget->SelectTheme(CaptureMode.Contains(TEXT("Arcade")) ? EAWArenaTheme::Arcade :
                CaptureMode.Contains(TEXT("Holographic")) ? EAWArenaTheme::Holographic : EAWArenaTheme::Industrial);
            if (UButton* Button = Cast<UButton>(ArenaSelectionScreenWidget->GetWidgetFromName(TEXT("ArenaStartButton"))))
                Button->OnClicked.Broadcast();
        }
    }
    else if (CaptureMode.StartsWith(TEXT("Survival"), ESearchCase::IgnoreCase))
    {
        OnScreenAction(EAWUIAction::OpenChallenges);
        if (ChallengeSelectionScreenWidget)
            if (UButton* Button = Cast<UButton>(ChallengeSelectionScreenWidget->GetWidgetFromName(TEXT("ChallengeSurvivalButton"))))
                Button->OnClicked.Broadcast();
        if (ArenaSelectionScreenWidget)
        {
            ArenaSelectionScreenWidget->SelectSize(EAWArenaSize::Compact);
            ArenaSelectionScreenWidget->SelectTheme(CaptureMode.Contains(TEXT("Arcade")) ? EAWArenaTheme::Arcade :
                CaptureMode.Contains(TEXT("Holographic")) ? EAWArenaTheme::Holographic : EAWArenaTheme::Industrial);
            if (UButton* Button = Cast<UButton>(ArenaSelectionScreenWidget->GetWidgetFromName(TEXT("ArenaStartButton"))))
                Button->OnClicked.Broadcast();
        }
        if (CaptureMode.Contains(TEXT("RoundTwo")) || CaptureMode.Contains(TEXT("Win")))
        {
            const int32 Rounds = CaptureMode.Contains(TEXT("Win")) ? 5 : 1;
            for (int32 Round = 0; Round < Rounds; ++Round)
            {
                if (AAWPlayerController* PC = Cast<AAWPlayerController>(GetOwningPlayer()))
                    PC->SubmitCommands(0, {EAWCommand::Wait});
                const AAWGameState* GS = GetWorld()->GetGameState<AAWGameState>();
                if (!GS || GS->ResolvedRound.Outcome.bMatchEnded)
                    break;
                OnNextRound();
            }
            OnReplaySetSpeed(4.f);
            ScreenshotDelay = CaptureMode.Contains(TEXT("Win")) ? 5.f : 2.f;
        }
    }
    else if (CaptureMode.StartsWith(TEXT("Evacuation"), ESearchCase::IgnoreCase) ||
             CaptureMode.StartsWith(TEXT("Recovery"), ESearchCase::IgnoreCase))
    {
        OnScreenAction(EAWUIAction::OpenChallenges);
        const bool bRecovery = CaptureMode.StartsWith(TEXT("Recovery"), ESearchCase::IgnoreCase);
        const TCHAR* Name = bRecovery ? TEXT("ChallengeRecoveryButton") : TEXT("ChallengeEvacuationButton");
        if (ChallengeSelectionScreenWidget)
            if (UButton* Button = Cast<UButton>(ChallengeSelectionScreenWidget->GetWidgetFromName(Name)))
                Button->OnClicked.Broadcast();
        if (ArenaSelectionScreenWidget)
        {
            ArenaSelectionScreenWidget->SelectSize(EAWArenaSize::Compact);
            ArenaSelectionScreenWidget->SelectTheme(CaptureMode.Contains(TEXT("Arcade")) ? EAWArenaTheme::Arcade :
                CaptureMode.Contains(TEXT("Holographic")) ? EAWArenaTheme::Holographic : EAWArenaTheme::Industrial);
            if (UButton* Button = Cast<UButton>(ArenaSelectionScreenWidget->GetWidgetFromName(TEXT("ArenaStartButton"))))
                Button->OnClicked.Broadcast();
        }
        if (CaptureMode.Contains(TEXT("Win")) || CaptureMode.Contains(TEXT("Beam")))
        {
            // A deterministic capture follows a valid route through the real submission/replay entry point.
            AAWGameState* GS = GetWorld()->GetGameState<AAWGameState>();
            Automata::RoundState State;
            if (GS && Automata::DecodeRoundState(GS->ResolvedRound.InitialArenaState.GetData(),
                    GS->ResolvedRound.InitialArenaState.Num(), State))
            {
                const int32 Width = State.gridWidth;
                const int32 Start = State.robotY[0]*Width+State.robotX[0];
                const int32 Target = GS->ResolvedRound.Rules.ExtractionY*Width+GS->ResolvedRound.Rules.ExtractionX;
                const int32 Other = State.robotY[1]*Width+State.robotX[1];
                TArray<int32> Parent, Queue;
                Parent.Init(INDEX_NONE, State.grid.size());
                Parent[Start] = Start; Queue.Add(Start);
                for (int32 I=0; I<Queue.Num() && Parent[Target] == INDEX_NONE; ++I)
                {
                    int32 Current = Queue[I];
                    for (int32 D=0; D<4; ++D)
                    {
                        int32 X = Current%Width+Automata::DirDX[D], Y = Current/Width+Automata::DirDY[D];
                        if (X<0 || Y<0 || X>=Width || Y>=State.gridHeight) continue;
                        int32 Next = Y*Width+X;
                        if (Next==Other || Parent[Next]!=INDEX_NONE || State.grid[Next]==Automata::CellType::Cover ||
                            State.grid[Next]==Automata::CellType::Wall) continue;
                        Parent[Next]=Current; Queue.Add(Next);
                    }
                }
                if (Parent[Target] != INDEX_NONE)
                {
                    TArray<int32> Route;
                    for (int32 Pos=Target; Pos!=Start; Pos=Parent[Pos]) Route.Insert(Pos,0);
                    TArray<EAWCommand> Commands;
                    int32 Facing = static_cast<int32>(State.robotFacing[0]), Pos=Start;
                    for (int32 Next : Route)
                    {
                        int32 DestDir = 0;
                        for (;DestDir<4;++DestDir)
                            if (Next%Width-Pos%Width==Automata::DirDX[DestDir] && Next/Width-Pos/Width==Automata::DirDY[DestDir]) break;
                        while (Facing!=DestDir)
                        {
                            if ((Facing+3)%4==DestDir) { Commands.Add(EAWCommand::TurnLeft); Facing=(Facing+3)%4; }
                            else { Commands.Add(EAWCommand::TurnRight); Facing=(Facing+1)%4; }
                        }
                        Commands.Add(EAWCommand::Move); Pos=Next;
                    }
                    GS->ResolvedRound.StartingSlot = 0;
                    if (AAWPlayerController* PC = Cast<AAWPlayerController>(GetOwningPlayer()))
                        PC->SubmitCommands(0, Commands);
                    OnReplaySetSpeed(4.f);
                    ScreenshotDelay = Commands.Num()/40.f + (CaptureMode.Contains(TEXT("Win")) ? 3.7f : 0.95f);
                    if (bRecovery && CaptureMode.Contains(TEXT("Win"))) ScreenshotDelay = Commands.Num()/40.f + 2.f;
                }
            }
        }
        else if (CaptureMode.Contains(TEXT("Loss")))
        {
            if (AAWGameState* GS = GetWorld()->GetGameState<AAWGameState>())
            {
                GS->SetActionPoints(0,0);
                if (AAWPlayerController* PC = Cast<AAWPlayerController>(GetOwningPlayer()))
                    PC->SubmitCommands(0,{EAWCommand::Wait});
                OnReplaySetSpeed(4.f);
                ScreenshotDelay=4.f;
            }
        }
    }
    else if (CaptureMode.Equals(TEXT("Difficulty"), ESearchCase::IgnoreCase))
    {
        OnSinglePlayerNav();
    }
    else if (CaptureMode.Equals(TEXT("LocalVersusDifficulty"), ESearchCase::IgnoreCase))
    {
        OnLocalMatch();
    }
    else if (CaptureMode.Equals(TEXT("LocalVersusArena"), ESearchCase::IgnoreCase))
    {
        OnLocalMatch();
        if (DifficultyScreenWidget)
            if (UButton* Button = Cast<UButton>(DifficultyScreenWidget->GetWidgetFromName(TEXT("DifficultyNormalButton"))))
                Button->OnClicked.Broadcast();
        ensure(GetCurrentScreen() == EAWScreen::ArenaSelection);
    }
    else if (CaptureMode.Equals(TEXT("ArenaSelection"), ESearchCase::IgnoreCase))
    {
        OnDifficultySelected(EAWDifficulty::Normal);
    }
    else if (CaptureMode.Equals(TEXT("SinglePlayerReplay"), ESearchCase::IgnoreCase))
    {
        bSinglePlayer = true;
        PendingDifficulty = EAWDifficulty::Hard;
        OnStartMatch(EAWArenaSize::Standard);
        if (AAWPlayerController *PlayerController = Cast<AAWPlayerController>(GetOwningPlayer()))
            PlayerController->SubmitCommands(0, {EAWCommand::Wait});
    }
    else if (CaptureMode.Equals(TEXT("PlanProjection"), ESearchCase::IgnoreCase) ||
             CaptureMode.Equals(TEXT("PlanProjectionRemoved"), ESearchCase::IgnoreCase))
    {
        StartLocalMatch();
        if (UUserWidget *Panel = Cast<UUserWidget>(
                ReplayAutopsyScreenWidget->GetWidgetFromName(TEXT("ProgrammingP1PanelWidget"))))
        {
            const TCHAR *Buttons[] = {
                TEXT("ProgrammingMoveButton"), TEXT("ProgrammingTurnLeftButton"),
                TEXT("ProgrammingMoveButton"), TEXT("ProgrammingFireButton"),
                TEXT("ProgrammingChargeShieldButton")};
            for (const TCHAR *ButtonName : Buttons)
                if (UButton *Button = Cast<UButton>(Panel->GetWidgetFromName(ButtonName)))
                    Button->OnClicked.Broadcast();

            if (CaptureMode.Equals(TEXT("PlanProjectionRemoved"), ESearchCase::IgnoreCase))
                if (UButton *RemoveButton = Cast<UButton>(
                        Panel->GetWidgetFromName(TEXT("ProgrammingRemoveActionButton"))))
                {
                    RemoveButton->OnClicked.Broadcast();
                    RemoveButton->OnClicked.Broadcast();
                }
        }
        ScreenshotDelay = 1.2f;
    }
    else if (CaptureMode.Equals(TEXT("ProgrammingSubmitted"), ESearchCase::IgnoreCase) ||
             CaptureMode.Equals(TEXT("ProgrammingReturned"), ESearchCase::IgnoreCase))
    {
        StartLocalMatch();
        if (UUserWidget *Panel = Cast<UUserWidget>(
                ReplayAutopsyScreenWidget->GetWidgetFromName(TEXT("ProgrammingP1PanelWidget"))))
        {
            if (UButton *MoveButton = Cast<UButton>(Panel->GetWidgetFromName(TEXT("ProgrammingMoveButton"))))
                MoveButton->OnClicked.Broadcast();
            if (UButton *SubmitButton = Cast<UButton>(Panel->GetWidgetFromName(TEXT("ProgrammingSubmitButton"))))
                SubmitButton->OnClicked.Broadcast();

            if (CaptureMode.Equals(TEXT("ProgrammingReturned"), ESearchCase::IgnoreCase))
            {
                ScreenshotDelay = 1.4f;
                TWeakObjectPtr<UUserWidget> WeakPanel = Panel;
                FTimerHandle ReturnTimer;
                GetWorld()->GetTimerManager().SetTimer(
                    ReturnTimer,
                    FTimerDelegate::CreateWeakLambda(this, [WeakPanel]()
                                                     {
                                                         if (UUserWidget *ProgrammingPanel = WeakPanel.Get())
                                                             if (UButton *ReturnButton = Cast<UButton>(ProgrammingPanel->GetWidgetFromName(TEXT("ProgrammingReturnToPlanningButton"))))
                                                                 ReturnButton->OnClicked.Broadcast(); }),
                    0.7f, false);
            }
        }
    }
    else if (CaptureMode.Equals(TEXT("ReplayBrowser"), ESearchCase::IgnoreCase))
    {
        OnReplayBrowserNav();
    }
    else if (CaptureMode.Equals(TEXT("LanguageReference"), ESearchCase::IgnoreCase))
    {
        OnLanguageRef();
    }
    else if (CaptureMode.Equals(TEXT("Replay"), ESearchCase::IgnoreCase))
    {
        StartLocalMatch();
        if (AAWPlayerController *PlayerController = Cast<AAWPlayerController>(GetOwningPlayer()))
        {
            PlayerController->SubmitCommands(0, {EAWCommand::Fire, EAWCommand::Move, EAWCommand::Fire});
            PlayerController->SubmitCommands(1, {EAWCommand::TurnRight, EAWCommand::Move, EAWCommand::Fire});
        }
    }
    else if (CaptureMode.Equals(TEXT("MatchResult"), ESearchCase::IgnoreCase) ||
             CaptureMode.Equals(TEXT("MatchResultReturn"), ESearchCase::IgnoreCase))
    {
        StartLocalMatch();
        ShowScreen(EAWScreen::ReplayAutopsy);
        if (MatchResultScrim)
            MatchResultScrim->SetVisibility(ESlateVisibility::Visible);
        if (MatchResultPopupWidget)
            MatchResultPopupWidget->ShowResult(0, 0, EAWMatchEndReason::Health, true);
        if (MatchResultPopupWidgetPlayerTwo)
            MatchResultPopupWidgetPlayerTwo->ShowResult(0, 1, EAWMatchEndReason::Health, true);
        if (CaptureMode.Equals(TEXT("MatchResultReturn"), ESearchCase::IgnoreCase))
        {
            ScreenshotDelay = 1.4f;
            TWeakObjectPtr<UAWMatchResultPopupWidget> WeakPopup = MatchResultPopupWidget;
            FTimerHandle ReturnTimer;
            GetWorld()->GetTimerManager().SetTimer(
                ReturnTimer,
                FTimerDelegate::CreateWeakLambda(this, [WeakPopup]()
                                                 {
                                                     if (UAWMatchResultPopupWidget *Popup = WeakPopup.Get())
                                                         if (UButton *ReturnButton = Cast<UButton>(Popup->GetWidgetFromName(TEXT("MatchResultReturnButton"))))
                                                             ReturnButton->OnClicked.Broadcast(); }),
                0.7f, false);
        }
    }
    else if (CaptureMode.Equals(TEXT("MuzzleVFX"), ESearchCase::IgnoreCase) ||
             CaptureMode.Equals(TEXT("ImpactVFX"), ESearchCase::IgnoreCase))
    {
        StartLocalMatch();
        if (AAWPlayerController *PlayerController = Cast<AAWPlayerController>(GetOwningPlayer()))
        {
            PlayerController->SubmitCommands(0, {EAWCommand::Fire});
            PlayerController->SubmitCommands(1, {EAWCommand::Fire});
        }
    }
    else if (CaptureMode.Equals(TEXT("ShieldVFX"), ESearchCase::IgnoreCase))
    {
        StartLocalMatch();
        if (AAWPlayerController *PlayerController = Cast<AAWPlayerController>(GetOwningPlayer()))
        {
            PlayerController->SubmitCommands(0, {EAWCommand::ChargeShield});
            PlayerController->SubmitCommands(1, {EAWCommand::Wait});
        }
    }
    else if (CaptureMode.Equals(TEXT("PickupVFX"), ESearchCase::IgnoreCase))
    {
        StartLocalMatch();
        AAWArenaRenderer *Renderer = FindOrSpawnRenderer();
        UClass *ItemClass = LoadClass<AAWItem>(nullptr, TEXT("/Game/Blueprints/Items/BP_ActionPointItem.BP_ActionPointItem_C"));
        if (Renderer && ItemClass)
        {
            const FVector ArenaCenter(8.f * AWVisualConfig::CellSize, 8.f * AWVisualConfig::CellSize, 42.f);
            AAWItem *Item = GetWorld()->SpawnActor<AAWItem>(
                ItemClass, Renderer->GetActorLocation() + ArenaCenter, FRotator::ZeroRotator);
            FTimerHandle PickupTimer;
            GetWorld()->GetTimerManager().SetTimer(
                PickupTimer,
                FTimerDelegate::CreateWeakLambda(Item, [Item]()
                                                 { Item->SetCollected(true, true); }),
                FMath::Max(0.05f, ScreenshotDelay - 0.15f), false);
        }
    }

    if (!FParse::Param(FCommandLine::Get(), TEXT("AutomataCaptureScreenshot")))
        return;

    const FString ScreenshotPath = FPaths::ProjectSavedDir() / TEXT("Screenshots") /
                                   FString::Printf(TEXT("HUD_%s.png"), *CaptureMode);
    FTimerHandle ScreenshotTimer;
    GetWorld()->GetTimerManager().SetTimer(
        ScreenshotTimer,
        FTimerDelegate::CreateLambda([ScreenshotPath]()
                                     { FScreenshotRequest::RequestScreenshot(ScreenshotPath, true, false); }),
        ScreenshotDelay, false);
    if (FParse::Param(FCommandLine::Get(), TEXT("AutomataCaptureExit")))
    {
        FTimerHandle ExitTimer;
        GetWorld()->GetTimerManager().SetTimer(
            ExitTimer,
            FTimerDelegate::CreateLambda([]()
                                         { FPlatformMisc::RequestExit(false); }),
            ScreenshotDelay + 0.75f, false);
    }
}

#else

void UAWHUDWidget::RunCaptureMode()
{
}

#endif
