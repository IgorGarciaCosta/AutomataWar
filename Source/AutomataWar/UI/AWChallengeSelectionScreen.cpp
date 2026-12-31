#include "AWScreenWidget.h"
#include "AWScreenBindings.h"
#include "AWUITypes.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/TextBlock.h"

namespace
{
    const TCHAR* ChallengeButtonNames[] = {TEXT("ChallengeEvacuationButton"), TEXT("ChallengeRecoveryButton"),
        TEXT("ChallengeSurvivalButton"), TEXT("ChallengeEfficiencyButton")};
    const TCHAR* ChallengeTitles[] = {TEXT("EVACUATION"), TEXT("RECOVERY"), TEXT("SURVIVAL"), TEXT("EFFICIENCY")};
}

void UAWChallengeSelectionScreen::NativeConstruct()
{
    Super::NativeConstruct();
    AW_BIND_SCREEN_BUTTON("ChallengeEvacuationButton", UAWChallengeSelectionScreen, OnEvacuation);
    AW_BIND_SCREEN_BUTTON("ChallengeRecoveryButton", UAWChallengeSelectionScreen, OnRecovery);
    AW_BIND_SCREEN_BUTTON("ChallengeSurvivalButton", UAWChallengeSelectionScreen, OnSurvival);
    AW_BIND_SCREEN_BUTTON("ChallengeEfficiencyButton", UAWChallengeSelectionScreen, OnEfficiency);
    AW_BIND_SCREEN_BUTTON("ChallengeBackButton", UAWChallengeSelectionScreen, OnBack);
    if (UTextBlock* Detail = Cast<UTextBlock>(GetWidgetFromName(TEXT("ChallengeRecoveryDetail"))))
        Detail->SetText(INVTEXT("Retrieve the artifact before your AP runs out."));
    if (UTextBlock* Detail = Cast<UTextBlock>(GetWidgetFromName(TEXT("ChallengeEfficiencyDetail"))))
        Detail->SetText(INVTEXT("Destroy the opponent while conserving your action points."));
    SelectChallenge(SelectedChallenge);
}

void UAWChallengeSelectionScreen::SelectChallenge(int32 Index)
{
    using namespace AWUIColors;
    SelectedChallenge = Index >= 0 && Index < UE_ARRAY_COUNT(ChallengeButtonNames) ? Index : INDEX_NONE;
    for (int32 I = 0; I < UE_ARRAY_COUNT(ChallengeButtonNames); ++I)
    {
        if (UButton* Button = Cast<UButton>(GetWidgetFromName(ChallengeButtonNames[I])))
        {
            const bool bSelected = I == SelectedChallenge;
            FButtonStyle Style = Button->GetStyle();
            Style.SetNormal(FSlateRoundedBoxBrush(bSelected ? FMath::Lerp(Panel, AccentCyan, 0.13f) : Panel,
                3.f, bSelected ? AccentCyan : Separator, bSelected ? 2.f : 1.f));
            Button->SetStyle(Style);
        }
    }
    if (UTextBlock* Status = Cast<UTextBlock>(GetWidgetFromName(TEXT("ChallengeSelectionStatus"))))
    {
        const FString Message = SelectedChallenge == INDEX_NONE ? FString(TEXT("SELECT A CHALLENGE TYPE")) :
            FString::Printf(TEXT("SELECTED // %s"), ChallengeTitles[SelectedChallenge]);
        Status->SetText(FText::FromString(Message));
    }
}

void UAWChallengeSelectionScreen::OnEvacuation() { SelectChallenge(0); BroadcastAction(EAWUIAction::StartEvacuation); }
void UAWChallengeSelectionScreen::OnRecovery() { SelectChallenge(1); BroadcastAction(EAWUIAction::StartRecovery); }
void UAWChallengeSelectionScreen::OnSurvival() { SelectChallenge(2); BroadcastAction(EAWUIAction::StartSurvival); }
void UAWChallengeSelectionScreen::OnEfficiency() { SelectChallenge(3); BroadcastAction(EAWUIAction::StartEfficiency); }
void UAWChallengeSelectionScreen::OnBack() { BroadcastAction(EAWUIAction::BackToMainMenu); }
