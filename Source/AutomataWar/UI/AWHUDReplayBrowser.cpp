#include "AWHUDWidget.h"
#include "AWScreenWidget.h"
#include "AutomataWar/Game/AWGameSubsystem.h"

void UAWHUDWidget::RefreshReplayList()
{
    if (!ReplayBrowserScreenWidget)
        return;

    ReplayBrowserScreenWidget->ResetReplays();
    ReplayFilenames.Reset();

    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    TArray<FAWReplayInfo> Replays = Sub->GetReplayList();
    for (const FAWReplayInfo &Info : Replays)
    {
        FString Label = FString::Printf(TEXT("%s (%d bytes)"), *Info.Filename, Info.FileSizeBytes);
        ReplayBrowserScreenWidget->AddReplay(Label);
        ReplayFilenames.Add(Info.Filename);
    }

    if (Replays.IsEmpty())
        ReplayBrowserScreenWidget->SetStatus(TEXT("No replays found in Saved/Replays/"));
    else
        ReplayBrowserScreenWidget->SelectFirstReplay();
}

void UAWHUDWidget::OnReplayLoad(const FString &Filename)
{
    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    FAWResolvedRound Round;
    FString Error;
    if (!Sub->LoadReplay(Filename, Round, Error))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(Error);
        return;
    }

    if (!InitializeReplay(Round))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Failed to resimulate replay."));
        return;
    }
    if (ReplayAutopsyScreenWidget)
        ReplayAutopsyScreenWidget->SetProgrammingMode(false, false);
    ShowScreen(EAWScreen::ReplayAutopsy);
}

void UAWHUDWidget::OnReplaySave()
{
    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    FString Filename = FString::Printf(TEXT("replay_%s"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    if (Sub->SaveReplay(Filename))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(FString::Printf(TEXT("Saved: %s"), *Filename));
        RefreshReplayList();
    }
    else
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Save failed (not in ReplayAutopsy phase?)."));
    }
}

void UAWHUDWidget::OnReplayExport(const FString &Filename)
{
    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    FString Base64;
    if (Sub->ExportReplayBase64(Filename, Base64))
    {
        if (ReplayBrowserScreenWidget)
        {
            ReplayBrowserScreenWidget->SetExportData(Base64);
            ReplayBrowserScreenWidget->SetStatus(TEXT("Exported to field above."));
        }
    }
    else
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Export failed."));
    }
}

void UAWHUDWidget::OnReplayImport()
{
    const FString Base64 = ReplayBrowserScreenWidget ? ReplayBrowserScreenWidget->GetImportData() : FString();
    if (Base64.IsEmpty())
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Paste base64 data first."));
        return;
    }

    UAWGameSubsystem *Sub = GetSubsystem();
    if (!Sub)
        return;

    FString Filename = FString::Printf(TEXT("imported_%s"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
    FString Error;
    if (Sub->ImportReplayBase64(Base64, Filename, Error))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(FString::Printf(TEXT("Imported: %s"), *Filename));
        RefreshReplayList();
    }
    else
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(Error);
    }
}

void UAWHUDWidget::OnReplayLoadSelected()
{
    const int32 ReplayIndex = ReplayBrowserScreenWidget ? ReplayBrowserScreenWidget->GetSelectedReplayIndex() : INDEX_NONE;
    if (!ReplayFilenames.IsValidIndex(ReplayIndex))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Select a replay first."));
        return;
    }
    OnReplayLoad(ReplayFilenames[ReplayIndex]);
}

void UAWHUDWidget::OnReplayExportSelected()
{
    const int32 ReplayIndex = ReplayBrowserScreenWidget ? ReplayBrowserScreenWidget->GetSelectedReplayIndex() : INDEX_NONE;
    if (!ReplayFilenames.IsValidIndex(ReplayIndex))
    {
        if (ReplayBrowserScreenWidget)
            ReplayBrowserScreenWidget->SetStatus(TEXT("Select a replay first."));
        return;
    }
    OnReplayExport(ReplayFilenames[ReplayIndex]);
}

void UAWHUDWidget::OnReplayRefresh() { RefreshReplayList(); }
