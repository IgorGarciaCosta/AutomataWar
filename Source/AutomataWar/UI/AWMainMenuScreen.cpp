#include "AWScreenWidget.h"
#include "AWScreenBindings.h"
#include "AWTypewriterTextBlock.h"
#include "AWUITypes.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"

void UAWMainMenuScreen::NativeConstruct()
{
    Super::NativeConstruct();
    AW_BIND_SCREEN_BUTTON("SinglePlayerButton", UAWMainMenuScreen, OnSinglePlayer);
    AW_BIND_SCREEN_BUTTON("ChallengesButton", UAWMainMenuScreen, OnOpenChallenges);
    AW_BIND_SCREEN_BUTTON("LocalMatchButton", UAWMainMenuScreen, OnLocalMatch);
    AW_BIND_SCREEN_BUTTON("OnlineMultiplayerButton", UAWMainMenuScreen, OnOpenOnlineMultiplayer);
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
void UAWMainMenuScreen::OnOpenChallenges() { BroadcastAction(EAWUIAction::OpenChallenges); }
void UAWMainMenuScreen::OnLocalMatch() { BroadcastAction(EAWUIAction::LocalMatch); }
void UAWMainMenuScreen::OnOpenOnlineMultiplayer() { BroadcastAction(EAWUIAction::OpenOnlineMultiplayer); }
void UAWMainMenuScreen::OnOpenReplayBrowser() { BroadcastAction(EAWUIAction::OpenReplayBrowser); }
void UAWMainMenuScreen::OnOpenLanguageReference() { BroadcastAction(EAWUIAction::OpenLanguageReference); }
void UAWMainMenuScreen::OnQuit() { BroadcastAction(EAWUIAction::Quit); }

void UAWDifficultyScreen::NativeConstruct()
{
    Super::NativeConstruct();
    WidgetTree->ForEachWidget([](UWidget* Widget)
    {
        if (UTextBlock* Label = Cast<UTextBlock>(Widget))
        {
            const int32 Size = FMath::RoundToInt(Label->GetFont().Size);
            const FString Name = Label->GetName();
            const bool bDisplay = Name.EndsWith(TEXT("Title")) || Name.EndsWith(TEXT("Value")) ||
                Name.EndsWith(TEXT("ButtonLabel"));
            Label->SetFont(bDisplay ? AWUIFonts::Display(Size) : AWUIFonts::Mono(Size));
        }
    });

    AW_BIND_SCREEN_BUTTON("DifficultyEasyButton", UAWDifficultyScreen, OnEasy);
    AW_BIND_SCREEN_BUTTON("DifficultyNormalButton", UAWDifficultyScreen, OnNormal);
    AW_BIND_SCREEN_BUTTON("DifficultyHardButton", UAWDifficultyScreen, OnHard);
    AW_BIND_SCREEN_BUTTON("DifficultyBackButton", UAWDifficultyScreen, OnBack);
    SetMatchMode(bSoloMatch);
}

void UAWDifficultyScreen::SetMatchMode(bool bSinglePlayer)
{
    bSoloMatch = bSinglePlayer;
    if (UTextBlock* Eyebrow = Cast<UTextBlock>(GetWidgetFromName(TEXT("SelectDifficultyEyebrow"))))
        Eyebrow->SetText(FText::FromString(bSinglePlayer ? TEXT("AW-80 // SINGLE PLAYER") : TEXT("AW-80 // LOCAL VERSUS")));
    if (UTextBlock* Subtitle = Cast<UTextBlock>(GetWidgetFromName(TEXT("SelectDifficultySubtitle"))))
        Subtitle->SetText(FText::FromString(bSinglePlayer ?
            TEXT("CHOOSE YOUR STARTING AP AND OPPONENT AI") : TEXT("CHOOSE THE STARTING AP FOR BOTH PLAYERS")));

    const EAWDifficulty Difficulties[] = {EAWDifficulty::Easy, EAWDifficulty::Normal, EAWDifficulty::Hard};
    const TCHAR* Keys[] = {TEXT("Easy"), TEXT("Normal"), TEXT("Hard")};
    const TCHAR* Profiles[] = {TEXT("BASIC AI"), TEXT("BALANCED AI"), TEXT("DEEP AI")};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Difficulties); ++Index)
    {
        const FString Prefix = FString(TEXT("Difficulty")) + Keys[Index];
        if (UTextBlock* Value = Cast<UTextBlock>(GetWidgetFromName(*(Prefix + TEXT("Value")))))
            Value->SetText(FText::AsNumber(GetStartingActionPoints(Difficulties[Index])));
        if (UTextBlock* Detail = Cast<UTextBlock>(GetWidgetFromName(*(Prefix + TEXT("Detail")))))
            Detail->SetText(FText::FromString(bSinglePlayer ? Profiles[Index] : TEXT("PER PLAYER")));
    }
}

void UAWDifficultyScreen::OnEasy() { BroadcastAction(EAWUIAction::DifficultyEasy); }
void UAWDifficultyScreen::OnNormal() { BroadcastAction(EAWUIAction::DifficultyNormal); }
void UAWDifficultyScreen::OnHard() { BroadcastAction(EAWUIAction::DifficultyHard); }
void UAWDifficultyScreen::OnBack() { BroadcastAction(EAWUIAction::BackToMainMenu); }
