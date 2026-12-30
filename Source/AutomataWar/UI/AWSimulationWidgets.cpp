#include "AWScreenWidget.h"
#include "AWScreenBindings.h"
#include "AWUITypes.h"
#include "AWUITheme.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Engine/TextureRenderTarget2D.h"

void UAWSimulationDockWidget::NativeConstruct()
{
    Super::NativeConstruct();
    AccentColor = AWUIColors::PlayerAccent(AccentColor.R > AccentColor.G || PlayerLabel.ToString().Contains(TEXT("2")) ? 1 : 0);
    AWUITheme::Apply(WidgetTree, AccentColor);
}
void UAWSimulationDockWidget::SynchronizeProperties()
{
    Super::SynchronizeProperties();
    AccentColor = AWUIColors::PlayerAccent(AccentColor.R > AccentColor.G || PlayerLabel.ToString().Contains(TEXT("2")) ? 1 : 0);
    if (SimulationDockTitle)
    {
        SimulationDockTitle->SetText(PlayerLabel);
        SimulationDockTitle->SetColorAndOpacity(FSlateColor(AccentColor));
    }
    if (SimulationDockDetails)
        SimulationDockDetails->SetColorAndOpacity(FSlateColor(AccentColor));
}
void UAWSimulationDockWidget::SetCommands(const TArray<EAWCommand> &Commands, int32 CurrentCommand)
{
    FString Text;
    for (int32 Index = 0; Index < Commands.Num(); ++Index)
        Text += FString::Printf(TEXT("%s %3d | %s\n"), Index == CurrentCommand ? TEXT(">>") : TEXT("  "), Index + 1, LexToString(Commands[Index]));
    if (SimulationDockCommandsText)
        SimulationDockCommandsText->SetText(FText::FromString(Text));
}
void UAWSimulationDockWidget::SetDetails(const FString &Details)
{
    if (SimulationDockDetails)
    {
        SimulationDockDetails->SetText(FText::FromString(Details));
        SimulationDockDetails->SetVisibility(Details.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }
}

void UAWSimulationScreen::SetCommands(const TArray<EAWCommand> &PlayerOneCommands, const TArray<EAWCommand> &PlayerTwoCommands)
{
    if (SimulationP1DockWidget)
        SimulationP1DockWidget->SetCommands(PlayerOneCommands);
    if (SimulationP2DockWidget)
        SimulationP2DockWidget->SetCommands(PlayerTwoCommands);
}
void UAWSimulationScreen::SetArenaRenderTarget(UTextureRenderTarget2D *RenderTarget)
{
    if (SimulationArenaFeed)
        SimulationArenaFeed->SetBrushResourceObject(RenderTarget);
}
void UAWSimulationScreen::SetPlayerDetails(int32 PlayerIndex, const FString &Details)
{
    UAWSimulationDockWidget *Dock = PlayerIndex == 0 ? SimulationP1DockWidget.Get() : SimulationP2DockWidget.Get();
    if (Dock)
        Dock->SetDetails(Details);
}

void UAWReplayAutopsyScreen::NativeConstruct()
{
    Super::NativeConstruct();
    AW_BIND_SCREEN_BUTTON("ReplayStartButton", UAWReplayAutopsyScreen, OnStart);
    AW_BIND_SCREEN_BUTTON("ReplayBackButton", UAWReplayAutopsyScreen, OnBack);
    AW_BIND_SCREEN_BUTTON("ReplayPauseButton", UAWReplayAutopsyScreen, OnPause);
    AW_BIND_SCREEN_BUTTON("ReplayPlayButton", UAWReplayAutopsyScreen, OnPlay);
    AW_BIND_SCREEN_BUTTON("ReplayStepButton", UAWReplayAutopsyScreen, OnStep);
    AW_BIND_SCREEN_BUTTON("ReplayQuarterButton", UAWReplayAutopsyScreen, OnSpeedQuarter);
    AW_BIND_SCREEN_BUTTON("ReplayNormalButton", UAWReplayAutopsyScreen, OnSpeedNormal);
    AW_BIND_SCREEN_BUTTON("ReplayDoubleButton", UAWReplayAutopsyScreen, OnSpeedDouble);
    AW_BIND_SCREEN_BUTTON("ReplayQuadButton", UAWReplayAutopsyScreen, OnSpeedQuadruple);
    AW_BIND_SCREEN_BUTTON("ReplayBackToMenuButton", UAWReplayAutopsyScreen, OnBackToMenu);
    AW_BIND_SCREEN_BUTTON("NextRoundButton", UAWReplayAutopsyScreen, OnNextRound);
    for (UAWProgrammingPanelWidget *Panel : {ProgrammingP1PanelWidget.Get(), ProgrammingP2PanelWidget.Get()})
    {
        if (!Panel)
            continue;
        Panel->OnSubmitted.RemoveAll(this);
        Panel->OnSubmitted.AddUObject(this, &UAWReplayAutopsyScreen::OnPanelSubmitted);
        Panel->OnPlanningReturned.RemoveAll(this);
        Panel->OnPlanningReturned.AddUObject(this, &UAWReplayAutopsyScreen::OnPanelReturned);
        Panel->OnCommandsChanged.RemoveAll(this);
        Panel->OnCommandsChanged.AddUObject(this, &UAWReplayAutopsyScreen::OnPanelCommandsChanged);
    }
    CreateSurvivalCounter();
    SetProgrammingMode(false, false);
}

UAWProgrammingPanelWidget *UAWReplayAutopsyScreen::GetProgrammingPanel(int32 PlayerIndex) const
{
    return PlayerIndex == 0 ? ProgrammingP1PanelWidget.Get() : ProgrammingP2PanelWidget.Get();
}
TArray<EAWCommand> UAWReplayAutopsyScreen::GetProgrammingCommands(int32 PlayerIndex) const
{
    if (const UAWProgrammingPanelWidget *Panel = GetProgrammingPanel(FMath::Clamp(PlayerIndex, 0, 1)))
        return Panel->GetCommands();
    return {};
}
void UAWReplayAutopsyScreen::ResolveProgrammingSubmission(int32 PlayerIndex, bool bAccepted)
{
    if (UAWProgrammingPanelWidget *Panel = GetProgrammingPanel(FMath::Clamp(PlayerIndex, 0, 1)))
        Panel->ResolveSubmission(bAccepted);
}
void UAWReplayAutopsyScreen::ResetProgrammingForNewRound(
    int32 Health0, int32 ActionPoints0, int32 Health1, int32 ActionPoints1)
{
    if (ProgrammingP1PanelWidget)
        ProgrammingP1PanelWidget->ResetForNewRound(Health0, ActionPoints0);
    if (ProgrammingP2PanelWidget)
        ProgrammingP2PanelWidget->ResetForNewRound(Health1, ActionPoints1);
}
void UAWReplayAutopsyScreen::SetProgrammingPlayerStats(int32 PlayerIndex, int32 Health, int32 ActionPoints)
{
    if (UAWProgrammingPanelWidget *Panel = GetProgrammingPanel(FMath::Clamp(PlayerIndex, 0, 1)))
        Panel->SetPlayerStats(Health, ActionPoints);
}
void UAWReplayAutopsyScreen::SetSinglePlayerMode(bool bSinglePlayer)
{
    if (ProgrammingP2PanelWidget)
        ProgrammingP2PanelWidget->SetAIControlled(bSinglePlayer);
}
void UAWReplayAutopsyScreen::SetProgrammingMode(bool bProgramming, bool bCanAdvanceRound)
{
    for (UAWProgrammingPanelWidget *Panel : {ProgrammingP1PanelWidget.Get(), ProgrammingP2PanelWidget.Get()})
        if (Panel)
            Panel->SetVisibility(bProgramming ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    for (UAWSimulationDockWidget *Dock : {ReplayP1DockWidget.Get(), ReplayP2DockWidget.Get()})
        if (Dock)
            Dock->SetVisibility(bProgramming ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (ReplayPlaybackControls)
        ReplayPlaybackControls->SetIsEnabled(!bProgramming);
    if (NextRoundButton)
        NextRoundButton->SetIsEnabled(!bProgramming && bCanAdvanceRound);
    if (ReplayEyebrow)
        ReplayEyebrow->SetText(bProgramming ? INVTEXT("MATCH PROGRAMMING") : INVTEXT("SIGNAL ARCHIVE // AFTER ACTION"));
    if (ReplayTitle)
        ReplayTitle->SetText(bProgramming ? INVTEXT("TACTICAL CONSOLE") : INVTEXT("TACTICAL PLAYBACK"));
    if (SurvivalCounterPanel)
        SurvivalCounterPanel->SetVisibility(ESlateVisibility::Collapsed);
    if (bProgramming && ReplaySpeedText)
        ReplaySpeedText->SetText(INVTEXT("PROGRAM BOTH COMBATANTS TO BEGIN"));
}
void UAWReplayAutopsyScreen::CreateSurvivalCounter()
{
    if (SurvivalCounterPanel || !ReplayArenaFeed || !WidgetTree)
        return;

    // Use the closest authored overlay containing the arena image, so the
    // counter remains aligned to the viewport even when its size changes.
    UOverlay* ArenaOverlay = nullptr;
    for (UPanelWidget* Parent = ReplayArenaFeed->GetParent(); Parent; Parent = Parent->GetParent())
        if ((ArenaOverlay = Cast<UOverlay>(Parent)))
            break;
    if (!ensure(ArenaOverlay))
        return;

    // A compact, transparent readout keeps the arena visible behind the HUD.
    SurvivalCounterPanel = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SurvivalCounterPanel"));

    SurvivalCounterText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SurvivalCounterText"));
    SurvivalCounterText->SetFont(AWUIFonts::Digital(16));
    SurvivalCounterText->SetJustification(ETextJustify::Center);
    SurvivalCounterText->SetText(INVTEXT("05"));
    SurvivalCounterText->SetShadowOffset(FVector2D(1.f, 1.f));
    SurvivalCounterText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
    SurvivalCounterPanel->AddChildToHorizontalBox(SurvivalCounterText)->SetVerticalAlignment(VAlign_Center);

    SurvivalCounterLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SurvivalCounterLabel"));
    SurvivalCounterLabel->SetFont(AWUIFonts::Mono(16));
    SurvivalCounterLabel->SetText(INVTEXT("ROUNDS LEFT"));
    SurvivalCounterLabel->SetShadowOffset(FVector2D(1.f, 1.f));
    SurvivalCounterLabel->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
    UHorizontalBoxSlot* LabelSlot = SurvivalCounterPanel->AddChildToHorizontalBox(SurvivalCounterLabel);
    LabelSlot->SetVerticalAlignment(VAlign_Center);
    LabelSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
    UOverlaySlot* OverlaySlot = ArenaOverlay->AddChildToOverlay(SurvivalCounterPanel);
    OverlaySlot->SetHorizontalAlignment(HAlign_Center);
    OverlaySlot->SetVerticalAlignment(VAlign_Top);
    OverlaySlot->SetPadding(FMargin(0.f, 28.f, 0.f, 0.f));
    SurvivalCounterPanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UAWReplayAutopsyScreen::SetSurvivalCounter(int32 RoundsRemaining, EAWArenaTheme Theme)
{
    if (ReplayTitle)
        ReplayTitle->SetText(INVTEXT("SURVIVAL"));
    if (ReplayEyebrow)
        ReplayEyebrow->SetText(INVTEXT("MISSION OBJECTIVE // STAY ALIVE"));
    if (SurvivalCounterPanel && SurvivalCounterText && SurvivalCounterLabel)
    {
        // Use the same readable UI accent hues as the themed arena.
        const FLinearColor& Accent = Theme == EAWArenaTheme::Holographic ? AWUIColors::AccentCyan
            : Theme == EAWArenaTheme::Arcade ? AWUIColors::AccentMagenta : AWUIColors::AccentAmber;
        SurvivalCounterText->SetColorAndOpacity(FSlateColor(Accent));
        SurvivalCounterLabel->SetColorAndOpacity(FSlateColor(Accent));
        SurvivalCounterPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
        SurvivalCounterText->SetText(FText::FromString(FString::Printf(TEXT("%02d"), FMath::Max(0, RoundsRemaining))));
    }
}
void UAWReplayAutopsyScreen::SetSpeed(float Speed)
{
    if (ReplaySpeedText)
        ReplaySpeedText->SetText(FText::FromString(FString::Printf(TEXT("Speed: %.2fx"), Speed)));
}
void UAWReplayAutopsyScreen::SetTelemetry(float Speed, int32 Step, int32 Total, bool bPlaying)
{
    if (ReplaySpeedText)
    {
        const int32 Ticks = FMath::Max(0, Step);
        ReplaySpeedText->SetText(FText::FromString(FString::Printf(
            TEXT("%s %02d:%02d.%d | %03d/%03d | %.2fx"),
            bPlaying ? TEXT("PLAY") : TEXT("HOLD"), Ticks/600, (Ticks/10)%60, Ticks%10,
            Ticks, FMath::Max(0, Total-1), Speed)));
    }
}
void UAWReplayAutopsyScreen::SetArenaRenderTarget(UTextureRenderTarget2D *RenderTarget)
{
    if (ReplayArenaFeed)
        ReplayArenaFeed->SetBrushResourceObject(RenderTarget);
}
void UAWReplayAutopsyScreen::SetCombatantData(int32 PlayerIndex, const TArray<EAWCommand> &Commands, int32 CurrentCommand, const FString &Details)
{
    UAWSimulationDockWidget *Dock = PlayerIndex == 0 ? ReplayP1DockWidget.Get() : ReplayP2DockWidget.Get();
    if (Dock)
    {
        Dock->SetCommands(Commands, CurrentCommand);
        Dock->SetDetails(Details);
    }
}
void UAWReplayAutopsyScreen::OnStart() { BroadcastAction(EAWUIAction::ReplayStart); }
void UAWReplayAutopsyScreen::OnBack() { BroadcastAction(EAWUIAction::ReplayBack); }
void UAWReplayAutopsyScreen::OnPause() { BroadcastAction(EAWUIAction::ReplayPause); }
void UAWReplayAutopsyScreen::OnPlay() { BroadcastAction(EAWUIAction::ReplayPlay); }
void UAWReplayAutopsyScreen::OnStep() { BroadcastAction(EAWUIAction::ReplayStep); }
void UAWReplayAutopsyScreen::OnSpeedQuarter() { BroadcastAction(EAWUIAction::ReplaySpeedQuarter); }
void UAWReplayAutopsyScreen::OnSpeedNormal() { BroadcastAction(EAWUIAction::ReplaySpeedNormal); }
void UAWReplayAutopsyScreen::OnSpeedDouble() { BroadcastAction(EAWUIAction::ReplaySpeedDouble); }
void UAWReplayAutopsyScreen::OnSpeedQuadruple() { BroadcastAction(EAWUIAction::ReplaySpeedQuadruple); }
void UAWReplayAutopsyScreen::OnBackToMenu() { BroadcastAction(EAWUIAction::BackToMainMenu); }
void UAWReplayAutopsyScreen::OnNextRound() { BroadcastAction(EAWUIAction::NextRound); }
void UAWReplayAutopsyScreen::OnPanelSubmitted(int32 PlayerIndex)
{
    BroadcastAction(PlayerIndex == 0 ? EAWUIAction::SubmitP1 : EAWUIAction::SubmitP2);
}
void UAWReplayAutopsyScreen::OnPanelReturned(int32 PlayerIndex)
{
    BroadcastAction(PlayerIndex == 0 ? EAWUIAction::ReturnToPlanningP1 : EAWUIAction::ReturnToPlanningP2);
}
void UAWReplayAutopsyScreen::OnPanelCommandsChanged(int32 PlayerIndex)
{
    OnProgrammingCommandsChanged.Broadcast(PlayerIndex);
}
