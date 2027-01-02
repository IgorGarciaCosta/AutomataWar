#include "AWScreenWidget.h"
#include "AWScreenBindings.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"

void UAWOnlineMultiplayerScreen::NativeConstruct()
{
    Super::NativeConstruct();
    AW_BIND_SCREEN_BUTTON("HostLanButton", UAWOnlineMultiplayerScreen, OnHostLAN);
    AW_BIND_SCREEN_BUTTON("FindLanButton", UAWOnlineMultiplayerScreen, OnFindLAN);
    AW_BIND_SCREEN_BUTTON("JoinSessionButton", UAWOnlineMultiplayerScreen, OnJoinSession);
    AW_BIND_SCREEN_BUTTON("JoinIpButton", UAWOnlineMultiplayerScreen, OnJoinIP);
    AW_BIND_SCREEN_BUTTON("OnlineBackButton", UAWOnlineMultiplayerScreen, OnBack);
}

FString UAWOnlineMultiplayerScreen::GetJoinIPAddress() const
{
    return JoinIPField ? JoinIPField->GetText().ToString().TrimStartAndEnd() : FString();
}
int32 UAWOnlineMultiplayerScreen::GetSelectedSessionIndex() const
{
    return SessionComboBox ? SessionComboBox->GetSelectedIndex() : INDEX_NONE;
}
void UAWOnlineMultiplayerScreen::ResetSessions()
{
    if (SessionComboBox)
        SessionComboBox->ClearOptions();
}
void UAWOnlineMultiplayerScreen::AddSession(const FString &Label)
{
    if (SessionComboBox)
        SessionComboBox->AddOption(Label);
}
void UAWOnlineMultiplayerScreen::SelectFirstSession()
{
    if (SessionComboBox)
        SessionComboBox->SetSelectedIndex(0);
}
void UAWOnlineMultiplayerScreen::OnHostLAN() { BroadcastAction(EAWUIAction::HostLAN); }
void UAWOnlineMultiplayerScreen::OnFindLAN() { BroadcastAction(EAWUIAction::FindLAN); }
void UAWOnlineMultiplayerScreen::OnJoinSession() { BroadcastAction(EAWUIAction::JoinSession); }
void UAWOnlineMultiplayerScreen::OnJoinIP() { BroadcastAction(EAWUIAction::JoinIP); }
void UAWOnlineMultiplayerScreen::OnBack() { BroadcastAction(EAWUIAction::BackToMainMenu); }
