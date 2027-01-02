#include "AWHUDWidget.h"
#include "AWScreenWidget.h"
#include "AWUITypes.h"
#include "AWUITheme.h"
#include "AutomataWar/Audio/AWAudioSubsystem.h"
#include "AutomataWar/Game/AWGameSubsystem.h"
#include "AutomataWar/Game/AWGameState.h"
#include "AutomataWar/Game/AWPlayerController.h"
#include "AutomataWar/Visual/AWPlanVisualizationSubsystem.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void UAWHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();
    AWUITheme::Apply(WidgetTree, AWUIColors::AccentCyan);

    UAWScreenWidget *Screens[] = {
        MainMenuScreenWidget, DifficultyScreenWidget, ArenaSelectionScreenWidget, ReplayAutopsyScreenWidget,
        ReplayBrowserScreenWidget, LanguageReferenceScreenWidget, ChallengeSelectionScreenWidget, OnlineMultiplayerScreenWidget, MatchResultPopupWidget,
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
        ReplayBrowserScreenWidget, LanguageReferenceScreenWidget, ChallengeSelectionScreenWidget, OnlineMultiplayerScreenWidget, MatchResultPopupWidget,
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

void UAWHUDWidget::OnErrorReceived(const FString &Message)
{
    SetStatus(Message, true);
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
