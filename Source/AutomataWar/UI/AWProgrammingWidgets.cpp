#include "AWScreenWidget.h"
#include "AWScreenBindings.h"
#include "AWUITypes.h"
#include "AWUITheme.h"
#include "AutomataWar/Core/AutomataRules.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"

void UAWProgrammingPanelWidget::NativeConstruct()
{
    Super::NativeConstruct();
    AccentColor = AWUIColors::PlayerAccent(PlayerIndex);
    AWUITheme::Apply(WidgetTree, AccentColor);
    AW_BIND_SCREEN_BUTTON("ProgrammingMoveButton", UAWProgrammingPanelWidget, OnMove);
    AW_BIND_SCREEN_BUTTON("ProgrammingFireButton", UAWProgrammingPanelWidget, OnFire);
    AW_BIND_SCREEN_BUTTON("ProgrammingTurnLeftButton", UAWProgrammingPanelWidget, OnTurnLeft);
    AW_BIND_SCREEN_BUTTON("ProgrammingTurnRightButton", UAWProgrammingPanelWidget, OnTurnRight);
    AW_BIND_SCREEN_BUTTON("ProgrammingTurnCannonLeftButton", UAWProgrammingPanelWidget, OnTurnCannonLeft);
    AW_BIND_SCREEN_BUTTON("ProgrammingTurnCannonRightButton", UAWProgrammingPanelWidget, OnTurnCannonRight);
    AW_BIND_SCREEN_BUTTON("ProgrammingWaitButton", UAWProgrammingPanelWidget, OnWait);
    AW_BIND_SCREEN_BUTTON("ProgrammingChargeShieldButton", UAWProgrammingPanelWidget, OnChargeShield);
    AW_BIND_SCREEN_BUTTON("ProgrammingAccelerateButton", UAWProgrammingPanelWidget, OnAccelerate);
    AW_BIND_SCREEN_BUTTON("ProgrammingRemoveActionButton", UAWProgrammingPanelWidget, OnRemove);
    AW_BIND_SCREEN_BUTTON("ProgrammingSubmitButton", UAWProgrammingPanelWidget, OnSubmit);
    AW_BIND_SCREEN_BUTTON("ProgrammingReturnToPlanningButton", UAWProgrammingPanelWidget, OnReturnToPlanning);
    ResetSubmissionState();
    RefreshCommands();
}
void UAWProgrammingPanelWidget::SynchronizeProperties()
{
    Super::SynchronizeProperties();
    AccentColor = AWUIColors::PlayerAccent(PlayerIndex);
    if (ProgrammingPlayerTitle)
    {
        ProgrammingPlayerTitle->SetText(PlayerLabel);
        ProgrammingPlayerTitle->SetColorAndOpacity(FSlateColor(AccentColor));
    }
    if (ProgrammingPlayerSlot)
        ProgrammingPlayerSlot->SetText(FText::FromString(FString::Printf(TEXT("SLOT %d"), PlayerIndex)));
    if (ProgrammingCommandsTitle)
        ProgrammingCommandsTitle->SetColorAndOpacity(FSlateColor(AccentColor));
    if (ProgrammingSubmitButton)
        ProgrammingSubmitButton->SetBackgroundColor(FLinearColor::White);
    if (ProgrammingReturnToPlanningButton)
        ProgrammingReturnToPlanningButton->SetBackgroundColor(FLinearColor::White);
}
void UAWProgrammingPanelWidget::NativeTick(const FGeometry &MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (PowerTransitionDirection == 0)
        return;

    PowerTransitionAlpha = FMath::Clamp(
        PowerTransitionAlpha + PowerTransitionDirection * InDeltaTime / PowerTransitionDuration,
        0.f, 1.f);
    ApplyPowerTransition();

    if (PowerTransitionDirection > 0 && PowerTransitionAlpha >= 1.f)
    {
        PowerTransitionDirection = 0;
        ProgrammingPanelContent->SetVisibility(ESlateVisibility::Hidden);
        ProgrammingShutdownLine->SetVisibility(ESlateVisibility::Collapsed);
        ProgrammingReturnLayer->SetVisibility(ESlateVisibility::Visible);
    }
    else if (PowerTransitionDirection < 0 && PowerTransitionAlpha <= 0.f)
    {
        PowerTransitionDirection = 0;
        ProgrammingPanelContent->SetIsEnabled(true);
        ProgrammingShutdownLine->SetVisibility(ESlateVisibility::Collapsed);
    }
}
FString UAWProgrammingPanelWidget::GetCommandText() const
{
    FString Text;
    for (EAWCommand Command : Commands)
        Text += FString::Printf(TEXT("%s\n"), LexToString(Command));
    return Text;
}
void UAWProgrammingPanelWidget::ResolveSubmission(bool bAccepted)
{
    bAwaitingSubmissionResult = false;
    bSubmitted = bAccepted;
    if (!bAccepted)
        StartPowerTransition(false);
}
void UAWProgrammingPanelWidget::ResetSubmissionState()
{
    bAwaitingSubmissionResult = false;
    bSubmitted = false;
    PowerTransitionAlpha = 0.f;
    PowerTransitionDirection = 0;
    ProgrammingPanelContent->SetVisibility(ESlateVisibility::Visible);
    ProgrammingPanelContent->SetIsEnabled(!bAIControlled);
    ProgrammingReturnLayer->SetVisibility(ESlateVisibility::Collapsed);
    ProgrammingShutdownLine->SetVisibility(ESlateVisibility::Collapsed);
    ApplyPowerTransition();
    RefreshCommands();
}
void UAWProgrammingPanelWidget::SetPlayerStats(int32 Health, int32 ActionPoints)
{
    PlayerHealth = FMath::Max(0, Health);
    AvailableActionPoints = FMath::Max(0, ActionPoints);
    RefreshCommands();
}
void UAWProgrammingPanelWidget::SetAIControlled(bool bInAIControlled)
{
    bAIControlled = bInAIControlled;
    Commands.Reset();
    if (ProgrammingPanelContent)
        ProgrammingPanelContent->SetIsEnabled(!bAIControlled);
    if (ProgrammingPlayerTitle)
        ProgrammingPlayerTitle->SetText(bAIControlled ? INVTEXT("AI OPPONENT") : PlayerLabel);
    if (ProgrammingSubmitButton)
        ProgrammingSubmitButton->SetVisibility(bAIControlled ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (ProgrammingReturnToPlanningButton)
        ProgrammingReturnToPlanningButton->SetVisibility(bAIControlled ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    RefreshCommands();
    OnCommandsChanged.Broadcast(PlayerIndex);
}
void UAWProgrammingPanelWidget::ResetForNewRound(int32 Health, int32 ActionPoints)
{
    Commands.Reset();
    SetPlayerStats(Health, ActionPoints);
    ResetSubmissionState();
    OnCommandsChanged.Broadcast(PlayerIndex);
}
void UAWProgrammingPanelWidget::AddCommand(EAWCommand Command)
{
    const int32 Cost = GetActionPointCost(Command);
    if (!bAIControlled && !bSubmitted && !bAwaitingSubmissionResult && Commands.Num() < Automata::MaxCommands &&
        Cost <= AvailableActionPoints)
    {
        Commands.Add(Command);
        AvailableActionPoints -= Cost;
        RefreshCommands();
        OnCommandsChanged.Broadcast(PlayerIndex);
    }
}
void UAWProgrammingPanelWidget::RefreshCommands()
{
    FString Text;
    for (int32 Index = 0; Index < Commands.Num(); ++Index)
        Text += FString::Printf(TEXT("%3d | %s\n"), Index + 1, LexToString(Commands[Index]));
    if (bAIControlled)
        Text = TEXT("AI QUEUE GENERATED AFTER YOUR SUBMISSION");
    else if (Text.IsEmpty())
        Text = TEXT("NO ACTIONS SELECTED");

    if (ProgrammingProgramText)
        ProgrammingProgramText->SetText(FText::FromString(Text));
    if (ProgrammingRemoveActionButton)
        ProgrammingRemoveActionButton->SetVisibility(bAIControlled || Commands.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (UTextBlock *Stats = Cast<UTextBlock>(GetWidgetFromName(TEXT("ProgrammingPlayerStats"))))
        Stats->SetText(FText::FromString(FString::Printf(TEXT("HP %d  |  AP %d"), PlayerHealth, AvailableActionPoints)));

    const bool bHasQueueCapacity = Commands.Num() < Automata::MaxCommands;
    const TPair<const TCHAR *, EAWCommand> CommandButtons[] = {
        {TEXT("ProgrammingMoveButton"), EAWCommand::Move},
        {TEXT("ProgrammingFireButton"), EAWCommand::Fire},
        {TEXT("ProgrammingTurnLeftButton"), EAWCommand::TurnLeft},
        {TEXT("ProgrammingTurnRightButton"), EAWCommand::TurnRight},
        {TEXT("ProgrammingTurnCannonLeftButton"), EAWCommand::TurnCannonLeft},
        {TEXT("ProgrammingTurnCannonRightButton"), EAWCommand::TurnCannonRight},
        {TEXT("ProgrammingWaitButton"), EAWCommand::Wait},
        {TEXT("ProgrammingChargeShieldButton"), EAWCommand::ChargeShield},
        {TEXT("ProgrammingAccelerateButton"), EAWCommand::Accelerate}};
    for (const TPair<const TCHAR *, EAWCommand> &Entry : CommandButtons)
        if (UButton *Button = Cast<UButton>(GetWidgetFromName(Entry.Key)))
            Button->SetIsEnabled(!bAIControlled && bHasQueueCapacity && GetActionPointCost(Entry.Value) <= AvailableActionPoints);
}
void UAWProgrammingPanelWidget::StartPowerTransition(bool bTurningOff)
{
    ProgrammingReturnLayer->SetVisibility(ESlateVisibility::Collapsed);
    ProgrammingPanelContent->SetVisibility(ESlateVisibility::Visible);
    ProgrammingPanelContent->SetIsEnabled(false);
    ProgrammingShutdownLine->SetVisibility(ESlateVisibility::HitTestInvisible);
    PowerTransitionDirection = bTurningOff ? 1 : -1;
}
void UAWProgrammingPanelWidget::ApplyPowerTransition()
{
    const float EasedAlpha = FMath::InterpEaseInOut(0.f, 1.f, PowerTransitionAlpha, 2.f);
    const float VerticalCollapse = FMath::Clamp(EasedAlpha / 0.68f, 0.f, 1.f);
    const float HorizontalCollapse = FMath::Clamp((EasedAlpha - 0.68f) / 0.32f, 0.f, 1.f);
    const FVector2D Scale(
        FMath::Lerp(1.f, 0.015f, HorizontalCollapse),
        FMath::Lerp(1.f, 0.025f, VerticalCollapse));

    ProgrammingPanelContent->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
    ProgrammingPanelContent->SetRenderScale(Scale);
    ProgrammingPanelContent->SetRenderOpacity(FMath::Lerp(1.f, 0.16f, HorizontalCollapse));
    ProgrammingShutdownLine->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
    ProgrammingShutdownLine->SetRenderScale(FVector2D(Scale.X, 1.f));
    ProgrammingShutdownLine->SetRenderOpacity(FMath::Sin(PI * PowerTransitionAlpha));
}
void UAWProgrammingPanelWidget::OnMove() { AddCommand(EAWCommand::Move); }
void UAWProgrammingPanelWidget::OnFire() { AddCommand(EAWCommand::Fire); }
void UAWProgrammingPanelWidget::OnTurnLeft() { AddCommand(EAWCommand::TurnLeft); }
void UAWProgrammingPanelWidget::OnTurnRight() { AddCommand(EAWCommand::TurnRight); }
void UAWProgrammingPanelWidget::OnTurnCannonLeft() { AddCommand(EAWCommand::TurnCannonLeft); }
void UAWProgrammingPanelWidget::OnTurnCannonRight() { AddCommand(EAWCommand::TurnCannonRight); }
void UAWProgrammingPanelWidget::OnWait() { AddCommand(EAWCommand::Wait); }
void UAWProgrammingPanelWidget::OnChargeShield() { AddCommand(EAWCommand::ChargeShield); }
void UAWProgrammingPanelWidget::OnAccelerate() { AddCommand(EAWCommand::Accelerate); }
void UAWProgrammingPanelWidget::OnRemove()
{
    if (!bAIControlled && !bSubmitted && !bAwaitingSubmissionResult && !Commands.IsEmpty())
    {
        AvailableActionPoints += GetActionPointCost(Commands.Last());
        Commands.Pop();
        RefreshCommands();
        OnCommandsChanged.Broadcast(PlayerIndex);
    }
}
void UAWProgrammingPanelWidget::OnSubmit()
{
    if (bAIControlled || bSubmitted || bAwaitingSubmissionResult || PowerTransitionDirection != 0)
        return;

    bAwaitingSubmissionResult = true;
    StartPowerTransition(true);
    OnSubmitted.Broadcast(PlayerIndex);
}
void UAWProgrammingPanelWidget::OnReturnToPlanning()
{
    if (bAIControlled || !bSubmitted || PowerTransitionDirection != 0)
        return;

    bSubmitted = false;
    OnPlanningReturned.Broadcast(PlayerIndex);
    StartPowerTransition(false);
}

void UAWProgrammingScreen::NativeConstruct()
{
    Super::NativeConstruct();
    AW_BIND_SCREEN_BUTTON("ProgrammingBackButton", UAWProgrammingScreen, OnBack);
    for (UAWProgrammingPanelWidget *Panel : {ProgrammingP1PanelWidget.Get(), ProgrammingP2PanelWidget.Get()})
    {
        if (!Panel)
            continue;
        Panel->OnSubmitted.RemoveAll(this);
        Panel->OnSubmitted.AddUObject(this, &UAWProgrammingScreen::OnPanelSubmitted);
        Panel->OnPlanningReturned.RemoveAll(this);
        Panel->OnPlanningReturned.AddUObject(this, &UAWProgrammingScreen::OnPanelReturned);
    }
}

UAWProgrammingPanelWidget *UAWProgrammingScreen::GetPanel(int32 PlayerIndex) const
{
    return PlayerIndex == 0 ? ProgrammingP1PanelWidget.Get() : ProgrammingP2PanelWidget.Get();
}
TArray<EAWCommand> UAWProgrammingScreen::GetCommands(int32 PlayerIndex) const
{
    if (const UAWProgrammingPanelWidget *Panel = GetPanel(FMath::Clamp(PlayerIndex, 0, 1)))
        return Panel->GetCommands();
    return {};
}
FString UAWProgrammingScreen::GetCommandText(int32 PlayerIndex) const
{
    if (const UAWProgrammingPanelWidget *Panel = GetPanel(FMath::Clamp(PlayerIndex, 0, 1)))
        return Panel->GetCommandText();
    return {};
}
void UAWProgrammingScreen::ResolveSubmission(int32 PlayerIndex, bool bAccepted)
{
    if (UAWProgrammingPanelWidget *Panel = GetPanel(FMath::Clamp(PlayerIndex, 0, 1)))
        Panel->ResolveSubmission(bAccepted);
}
void UAWProgrammingScreen::ResetSubmissionState()
{
    if (ProgrammingP1PanelWidget)
        ProgrammingP1PanelWidget->ResetSubmissionState();
    if (ProgrammingP2PanelWidget)
        ProgrammingP2PanelWidget->ResetSubmissionState();
}
void UAWProgrammingScreen::ResetForNewRound(
    int32 Health0, int32 ActionPoints0, int32 Health1, int32 ActionPoints1)
{
    if (ProgrammingP1PanelWidget)
        ProgrammingP1PanelWidget->ResetForNewRound(Health0, ActionPoints0);
    if (ProgrammingP2PanelWidget)
        ProgrammingP2PanelWidget->ResetForNewRound(Health1, ActionPoints1);
}
void UAWProgrammingScreen::SetPlayerStats(int32 PlayerIndex, int32 Health, int32 ActionPoints)
{
    if (UAWProgrammingPanelWidget *Panel = GetPanel(FMath::Clamp(PlayerIndex, 0, 1)))
        Panel->SetPlayerStats(Health, ActionPoints);
}
void UAWProgrammingScreen::SetSinglePlayerMode(bool bSinglePlayer)
{
    if (ProgrammingP2PanelWidget)
        ProgrammingP2PanelWidget->SetAIControlled(bSinglePlayer);
}
void UAWProgrammingScreen::OnBack() { BroadcastAction(EAWUIAction::BackToMainMenu); }
void UAWProgrammingScreen::OnPanelSubmitted(int32 PlayerIndex)
{
    BroadcastAction(PlayerIndex == 0 ? EAWUIAction::SubmitP1 : EAWUIAction::SubmitP2);
}
void UAWProgrammingScreen::OnPanelReturned(int32 PlayerIndex)
{
    BroadcastAction(PlayerIndex == 0 ? EAWUIAction::ReturnToPlanningP1 : EAWUIAction::ReturnToPlanningP2);
}
