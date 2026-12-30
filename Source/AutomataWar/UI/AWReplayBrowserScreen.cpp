#include "AWScreenWidget.h"
#include "AWScreenBindings.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"

void UAWReplayBrowserScreen::NativeConstruct()
{
    Super::NativeConstruct();
    AW_BIND_SCREEN_BUTTON("ReplayBrowserBackButton", UAWReplayBrowserScreen, OnBack);
    AW_BIND_SCREEN_BUTTON("ReplayRefreshButton", UAWReplayBrowserScreen, OnRefresh);
    AW_BIND_SCREEN_BUTTON("ReplaySaveButton", UAWReplayBrowserScreen, OnSave);
    AW_BIND_SCREEN_BUTTON("ReplayLoadButton", UAWReplayBrowserScreen, OnLoad);
    AW_BIND_SCREEN_BUTTON("ReplayExportButton", UAWReplayBrowserScreen, OnExport);
    AW_BIND_SCREEN_BUTTON("ReplayImportButton", UAWReplayBrowserScreen, OnImport);
}
int32 UAWReplayBrowserScreen::GetSelectedReplayIndex() const
{
    return ReplayComboBox ? ReplayComboBox->GetSelectedIndex() : INDEX_NONE;
}
FString UAWReplayBrowserScreen::GetImportData() const
{
    return ImportField ? ImportField->GetText().ToString().TrimStartAndEnd() : FString();
}
void UAWReplayBrowserScreen::ResetReplays()
{
    if (ReplayComboBox)
        ReplayComboBox->ClearOptions();
}
void UAWReplayBrowserScreen::AddReplay(const FString &Label)
{
    if (ReplayComboBox)
        ReplayComboBox->AddOption(Label);
}
void UAWReplayBrowserScreen::SelectFirstReplay()
{
    if (ReplayComboBox)
        ReplayComboBox->SetSelectedIndex(0);
}
void UAWReplayBrowserScreen::SetExportData(const FString &Data)
{
    if (ExportField)
        ExportField->SetText(FText::FromString(Data));
}
void UAWReplayBrowserScreen::SetStatus(const FString &Status)
{
    if (ReplayBrowserStatus)
        ReplayBrowserStatus->SetText(FText::FromString(Status));
}
void UAWReplayBrowserScreen::OnBack() { BroadcastAction(EAWUIAction::BackToMainMenu); }
void UAWReplayBrowserScreen::OnRefresh() { BroadcastAction(EAWUIAction::ReplayRefresh); }
void UAWReplayBrowserScreen::OnSave() { BroadcastAction(EAWUIAction::ReplaySave); }
void UAWReplayBrowserScreen::OnLoad() { BroadcastAction(EAWUIAction::ReplayLoad); }
void UAWReplayBrowserScreen::OnExport() { BroadcastAction(EAWUIAction::ReplayExport); }
void UAWReplayBrowserScreen::OnImport() { BroadcastAction(EAWUIAction::ReplayImport); }

void UAWLanguageReferenceScreen::NativeConstruct()
{
    Super::NativeConstruct();
    AW_BIND_SCREEN_BUTTON("LanguageBackButton", UAWLanguageReferenceScreen, OnBack);
}
void UAWLanguageReferenceScreen::SetReference(const FString &Reference)
{
    if (LanguageReferenceText)
        LanguageReferenceText->SetText(FText::FromString(Reference));
}
void UAWLanguageReferenceScreen::OnBack() { BroadcastAction(EAWUIAction::BackToMainMenu); }
