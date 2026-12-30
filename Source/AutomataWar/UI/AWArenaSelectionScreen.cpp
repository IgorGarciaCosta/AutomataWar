#include "AWScreenWidget.h"
#include "AWScreenBindings.h"
#include "AWUITypes.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/TextBlock.h"

void UAWArenaSelectionScreen::NativeConstruct()
{
    Super::NativeConstruct();
    SizeButtons = {
        Cast<UButton>(GetWidgetFromName(TEXT("ArenaCompactButton"))),
        Cast<UButton>(GetWidgetFromName(TEXT("ArenaStandardButton"))),
        Cast<UButton>(GetWidgetFromName(TEXT("ArenaExpandedButton")))};
    ThemeButtons = {
        Cast<UButton>(GetWidgetFromName(TEXT("ArenaIndustrialButton"))),
        Cast<UButton>(GetWidgetFromName(TEXT("ArenaHolographicButton"))),
        Cast<UButton>(GetWidgetFromName(TEXT("ArenaArcadeButton")))};
    SelectionSummary = Cast<UTextBlock>(GetWidgetFromName(TEXT("ArenaSelectionSummary")));
    for (UButton* Button : SizeButtons)
        if (!ensure(Button)) return;
    for (UButton* Button : ThemeButtons)
        if (!ensure(Button)) return;
    if (!ensure(SelectionSummary)) return;

    SizeButtons[0]->OnClicked.AddUniqueDynamic(this, &UAWArenaSelectionScreen::OnCompact);
    SizeButtons[1]->OnClicked.AddUniqueDynamic(this, &UAWArenaSelectionScreen::OnStandard);
    SizeButtons[2]->OnClicked.AddUniqueDynamic(this, &UAWArenaSelectionScreen::OnExpanded);
    ThemeButtons[0]->OnClicked.AddUniqueDynamic(this, &UAWArenaSelectionScreen::OnIndustrial);
    ThemeButtons[1]->OnClicked.AddUniqueDynamic(this, &UAWArenaSelectionScreen::OnHolographic);
    ThemeButtons[2]->OnClicked.AddUniqueDynamic(this, &UAWArenaSelectionScreen::OnArcade);
    AW_BIND_SCREEN_BUTTON("ArenaBackButton", UAWArenaSelectionScreen, OnBack);
    AW_BIND_SCREEN_BUTTON("ArenaStartButton", UAWArenaSelectionScreen, OnStart);

    // Fonts are loose project resources; resolve them on the player's machine.
    WidgetTree->ForEachWidget([](UWidget* Widget)
    {
        if (UTextBlock* Label = Cast<UTextBlock>(Widget))
        {
            const int32 Size = FMath::RoundToInt(Label->GetFont().Size);
            Label->SetFont(Label->GetName().StartsWith(TEXT("ArenaDisplayLabel")) ?
                AWUIFonts::Display(Size) : AWUIFonts::Mono(Size));
        }
    });
    bSelectorBuilt = true;
    UpdateSelection();
}

void UAWArenaSelectionScreen::UpdateSelection()
{
    if (!bSelectorBuilt)
        return;
    using namespace AWUIColors;
    auto StyleButton = [](UButton *Button, bool bSelected, FLinearColor Tone)
    {
        FButtonStyle S = Button->GetStyle();
        const FLinearColor Fill = bSelected ? FMath::Lerp(Panel,Tone,0.18f) : Panel;
        S.SetNormal(FSlateRoundedBoxBrush(Fill,3.f,bSelected ? Tone : Separator,bSelected?3.f:1.f));
        S.SetHovered(FSlateRoundedBoxBrush(FMath::Lerp(Panel,Tone,0.16f),3.f,Tone,2.f));
        S.SetPressed(FSlateRoundedBoxBrush(FMath::Lerp(Panel,Tone,0.27f),3.f,Tone,2.f));
        Button->SetStyle(S);
    };
    const FLinearColor Tones[] = {AccentAmber,AccentCyan,AccentMagenta};
    for (int32 I=0;I<SizeButtons.Num();++I)
        StyleButton(SizeButtons[I],I==static_cast<int32>(SelectedSize),AccentCyan);
    for (int32 I=0;I<ThemeButtons.Num();++I)
        StyleButton(ThemeButtons[I],I==static_cast<int32>(SelectedTheme),Tones[I]);
    const TCHAR *Names[] = {TEXT("INDUSTRIAL HANGAR"),TEXT("HOLOGRAPHIC TERMINAL"),TEXT("ARCADE ARENA")};
    const FIntPoint Size = GetArenaGridSize(SelectedSize);
    SelectionSummary->SetText(FText::FromString(FString::Printf(TEXT("%d x %d  //  %s"),Size.X,Size.Y,Names[static_cast<int32>(SelectedTheme)])));
}

void UAWArenaSelectionScreen::SelectSize(EAWArenaSize Size) { SelectedSize=Size; UpdateSelection(); }

void UAWArenaSelectionScreen::SelectTheme(EAWArenaTheme Theme) { SelectedTheme=Theme; UpdateSelection(); }

void UAWArenaSelectionScreen::OnCompact() { SelectSize(EAWArenaSize::Compact); }

void UAWArenaSelectionScreen::OnStandard() { SelectSize(EAWArenaSize::Standard); }

void UAWArenaSelectionScreen::OnExpanded() { SelectSize(EAWArenaSize::Expanded); }

void UAWArenaSelectionScreen::OnIndustrial() { SelectTheme(EAWArenaTheme::Industrial); }

void UAWArenaSelectionScreen::OnHolographic() { SelectTheme(EAWArenaTheme::Holographic); }

void UAWArenaSelectionScreen::OnArcade() { SelectTheme(EAWArenaTheme::Arcade); }

void UAWArenaSelectionScreen::OnStart() { BroadcastAction(EAWUIAction::ArenaStart); }

void UAWArenaSelectionScreen::OnBack() { BroadcastAction(EAWUIAction::BackToDifficulty); }
