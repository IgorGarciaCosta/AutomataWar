#include "AWScreenWidget.h"
#include "AWScreenBindings.h"
#include "AWUITypes.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "UObject/Class.h"

namespace
{
    /** Stable entry order in /Game/UI/Data/E_MatchResultMessage. */
    enum class EResultMessageIndex : int32
    {
        WinByHealth,
        WinByActionPoints,
        LoseByHealth,
        LoseByActionPoints,
        Draw
    };
}

void UAWMatchResultPopupWidget::NativeConstruct()
{
    Super::NativeConstruct();
    AW_BIND_SCREEN_BUTTON("MatchResultReturnButton", UAWMatchResultPopupWidget, OnReturnToMainMenu);
    SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
    SetVisibility(ESlateVisibility::Collapsed);
}
void UAWMatchResultPopupWidget::NativeTick(const FGeometry &MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (TransitionDirection == 0)
        return;

    TransitionAlpha = FMath::Clamp(
        TransitionAlpha + TransitionDirection * InDeltaTime / TransitionDuration,
        0.f, 1.f);
    ApplyTransition();

    if (TransitionDirection > 0 && TransitionAlpha >= 1.f)
    {
        TransitionDirection = 0;
    }
    else if (TransitionDirection < 0 && TransitionAlpha <= 0.f)
    {
        TransitionDirection = 0;
        SetVisibility(ESlateVisibility::Collapsed);
        BroadcastAction(EAWUIAction::BackToMainMenu);
    }
}
void UAWMatchResultPopupWidget::ShowResult(int32 WinnerSlot, int32 ViewerSlot,
                                           EAWMatchEndReason EndReason, bool bUsePlayerLabels)
{
    if (MatchResultText)
    {
        MatchResultText->SetText(FormatResultText(
            WinnerSlot, ViewerSlot, EndReason, bUsePlayerLabels, MatchResultMessageEnum));
        const bool bDraw = WinnerSlot != 0 && WinnerSlot != 1;
        MatchResultText->SetColorAndOpacity(FSlateColor(bDraw ? AWUIColors::AccentAmber :
            WinnerSlot == ViewerSlot ? AWUIColors::AccentCyan : AWUIColors::AccentMagenta));
    }
    if (MatchResultReturnButton)
        MatchResultReturnButton->SetIsEnabled(true);

    TransitionAlpha = 0.f;
    TransitionDirection = 1;
    SetVisibility(ESlateVisibility::Visible);
    ApplyTransition();
}
FText UAWMatchResultPopupWidget::FormatResultText(int32 WinnerSlot, int32 ViewerSlot,
                                                  EAWMatchEndReason EndReason, bool bUsePlayerLabels,
                                                  const UEnum *MessageEnum)
{
    if (EndReason == EAWMatchEndReason::Recovery)
        return WinnerSlot == ViewerSlot ? INVTEXT("VICTORY // ARTIFACT RECOVERED") : INVTEXT("DEFEAT // ARTIFACT LOST");
    if (EndReason == EAWMatchEndReason::Survival)
        return WinnerSlot == ViewerSlot ? INVTEXT("VICTORY // SURVIVAL COMPLETE") : INVTEXT("DEFEAT // SURVIVOR ESCAPED");
    if (EndReason == EAWMatchEndReason::Extraction)
        return WinnerSlot == ViewerSlot ? INVTEXT("VICTORY // EXTRACTION COMPLETE") : INVTEXT("DEFEAT // TARGET EXTRACTED");
    const bool bDraw = WinnerSlot != 0 && WinnerSlot != 1;
    const bool bViewerWon = WinnerSlot == ViewerSlot;
    const EResultMessageIndex MessageIndex = bDraw
                                                 ? EResultMessageIndex::Draw
                                             : EndReason == EAWMatchEndReason::ActionPoints
                                                 ? (bViewerWon ? EResultMessageIndex::WinByActionPoints
                                                               : EResultMessageIndex::LoseByActionPoints)
                                                 : (bViewerWon ? EResultMessageIndex::WinByHealth
                                                               : EResultMessageIndex::LoseByHealth);
    if (!MessageEnum)
        MessageEnum = LoadObject<UEnum>(nullptr,
                                        TEXT("/Game/UI/Data/E_MatchResultMessage.E_MatchResultMessage"));
    const FText Message = MessageEnum && static_cast<int32>(MessageIndex) < MessageEnum->NumEnums() - 1
                              ? MessageEnum->GetDisplayNameTextByIndex(static_cast<int32>(MessageIndex))
                              : INVTEXT("MATCH RESULT UNAVAILABLE");
    return bUsePlayerLabels
               ? FText::Format(INVTEXT("P{0}: {1}"), FText::AsNumber(ViewerSlot + 1), Message)
               : Message;
}
void UAWMatchResultPopupWidget::OnReturnToMainMenu()
{
    if (TransitionDirection != 0 || TransitionAlpha <= 0.f)
        return;
    if (MatchResultReturnButton)
        MatchResultReturnButton->SetIsEnabled(false);
    TransitionDirection = -1;
}
void UAWMatchResultPopupWidget::ApplyTransition()
{
    const float EasedAlpha = FMath::InterpEaseOut(0.f, 1.f, TransitionAlpha, 3.f);
    SetRenderTranslation(FVector2D(0.f, FMath::Lerp(900.f, 0.f, EasedAlpha)));
    SetRenderOpacity(EasedAlpha);
}
