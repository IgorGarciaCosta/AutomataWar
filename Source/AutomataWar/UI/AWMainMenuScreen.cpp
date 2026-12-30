#include "AWScreenWidget.h"
#include "AWScreenBindings.h"
#include "AWTypewriterTextBlock.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"

namespace
{
    /** Build difficulty copy from the same AP rule used to initialize matches. */
    FText MakeDifficultyDetail(EAWDifficulty Difficulty, const TCHAR *AIProfile)
    {
        return FText::FromString(FString::Printf(
            TEXT("%d AP // %s"), GetStartingActionPoints(Difficulty), AIProfile));
    }
}
void UAWMainMenuScreen::NativeConstruct()
{
    Super::NativeConstruct();
    AW_BIND_SCREEN_BUTTON("SinglePlayerButton", UAWMainMenuScreen, OnSinglePlayer);
    AW_BIND_SCREEN_BUTTON("ChallengesButton", UAWMainMenuScreen, OnOpenChallenges);
    AW_BIND_SCREEN_BUTTON("LocalMatchButton", UAWMainMenuScreen, OnLocalMatch);
    AW_BIND_SCREEN_BUTTON("HostLanButton", UAWMainMenuScreen, OnHostLAN);
    AW_BIND_SCREEN_BUTTON("FindLanButton", UAWMainMenuScreen, OnFindLAN);
    AW_BIND_SCREEN_BUTTON("JoinSessionButton", UAWMainMenuScreen, OnJoinSession);
    AW_BIND_SCREEN_BUTTON("JoinIpButton", UAWMainMenuScreen, OnJoinIP);
    AW_BIND_SCREEN_BUTTON("ReplayBrowserButton", UAWMainMenuScreen, OnOpenReplayBrowser);
    AW_BIND_SCREEN_BUTTON("LanguageReferenceButton", UAWMainMenuScreen, OnOpenLanguageReference);
    AW_BIND_SCREEN_BUTTON("QuitButton", UAWMainMenuScreen, OnQuit);
}
void UAWMainMenuScreen::OnSinglePlayer() { BroadcastAction(EAWUIAction::SinglePlayer); }
void UAWMainMenuScreen::PlayTitleAnimation()
{
    if (MainTypewriterTitle)
        MainTypewriterTitle->PlayTypewriter();
}
FString UAWMainMenuScreen::GetJoinIPAddress() const
{
    return JoinIPField ? JoinIPField->GetText().ToString().TrimStartAndEnd() : FString();
}
int32 UAWMainMenuScreen::GetSelectedSessionIndex() const
{
    return SessionComboBox ? SessionComboBox->GetSelectedIndex() : INDEX_NONE;
}
void UAWMainMenuScreen::ResetSessions()
{
    if (SessionComboBox)
        SessionComboBox->ClearOptions();
}
void UAWMainMenuScreen::AddSession(const FString &Label)
{
    if (SessionComboBox)
        SessionComboBox->AddOption(Label);
}
void UAWMainMenuScreen::SelectFirstSession()
{
    if (SessionComboBox)
        SessionComboBox->SetSelectedIndex(0);
}
void UAWMainMenuScreen::OnOpenChallenges() { BroadcastAction(EAWUIAction::OpenChallenges); }
void UAWMainMenuScreen::OnLocalMatch() { BroadcastAction(EAWUIAction::LocalMatch); }
void UAWMainMenuScreen::OnHostLAN() { BroadcastAction(EAWUIAction::HostLAN); }
void UAWMainMenuScreen::OnFindLAN() { BroadcastAction(EAWUIAction::FindLAN); }
void UAWMainMenuScreen::OnJoinSession() { BroadcastAction(EAWUIAction::JoinSession); }
void UAWMainMenuScreen::OnJoinIP() { BroadcastAction(EAWUIAction::JoinIP); }
void UAWMainMenuScreen::OnOpenReplayBrowser() { BroadcastAction(EAWUIAction::OpenReplayBrowser); }
void UAWMainMenuScreen::OnOpenLanguageReference() { BroadcastAction(EAWUIAction::OpenLanguageReference); }
void UAWMainMenuScreen::OnQuit() { BroadcastAction(EAWUIAction::Quit); }

void UAWDifficultyScreen::NativeConstruct()
{
    Super::NativeConstruct();
    if (UTextBlock *Eyebrow = Cast<UTextBlock>(GetWidgetFromName(TEXT("SelectDifficultyEyebrow"))))
        Eyebrow->SetText(FText::FromString(TEXT("MATCH SETUP")));
    if (UTextBlock *Subtitle = Cast<UTextBlock>(GetWidgetFromName(TEXT("SelectDifficultySubtitle"))))
        Subtitle->SetText(FText::FromString(TEXT("CHOOSE STARTING AP; SOLO ALSO SETS AI DEPTH.")));
    if (UTextBlock *EasyDetail = Cast<UTextBlock>(GetWidgetFromName(TEXT("DifficultyEasyDetail"))))
        EasyDetail->SetText(MakeDifficultyDetail(EAWDifficulty::Easy, TEXT("BASIC AI IN SOLO")));
    if (UTextBlock *NormalDetail = Cast<UTextBlock>(GetWidgetFromName(TEXT("DifficultyNormalDetail"))))
        NormalDetail->SetText(MakeDifficultyDetail(EAWDifficulty::Normal, TEXT("BALANCED AI IN SOLO")));
    if (UTextBlock *HardDetail = Cast<UTextBlock>(GetWidgetFromName(TEXT("DifficultyHardDetail"))))
        HardDetail->SetText(MakeDifficultyDetail(EAWDifficulty::Hard, TEXT("DEEP AI IN SOLO")));
    AW_BIND_SCREEN_BUTTON("DifficultyEasyButton", UAWDifficultyScreen, OnEasy);
    AW_BIND_SCREEN_BUTTON("DifficultyNormalButton", UAWDifficultyScreen, OnNormal);
    AW_BIND_SCREEN_BUTTON("DifficultyHardButton", UAWDifficultyScreen, OnHard);
    AW_BIND_SCREEN_BUTTON("DifficultyBackButton", UAWDifficultyScreen, OnBack);
}
void UAWDifficultyScreen::OnEasy() { BroadcastAction(EAWUIAction::DifficultyEasy); }
void UAWDifficultyScreen::OnNormal() { BroadcastAction(EAWUIAction::DifficultyNormal); }
void UAWDifficultyScreen::OnHard() { BroadcastAction(EAWUIAction::DifficultyHard); }
void UAWDifficultyScreen::OnBack() { BroadcastAction(EAWUIAction::BackToMainMenu); }
