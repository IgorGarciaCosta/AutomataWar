#include "AWUITheme.h"
#include "AWUITypes.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"

namespace
{
    using namespace AWUIColors;
    FSlateRoundedBoxBrush Frame(FLinearColor Fill, FLinearColor Outline, float Thickness = 1.f)
    {
        return FSlateRoundedBoxBrush(Fill, 2.f, Outline, Thickness);
    }

    FLinearColor DimAccent(FLinearColor Accent, float Amount)
    {
        return FMath::Lerp(Panel, Accent, Amount);
    }

    bool Has(const FString &Name, const TCHAR *Part) { return Name.Contains(Part, ESearchCase::IgnoreCase); }

    bool IsPrimary(const FString &Name)
    {
        return Has(Name, TEXT("SinglePlayer")) || Has(Name, TEXT("Submit")) ||
            Has(Name, TEXT("NextRound")) || Has(Name, TEXT("JoinSession")) ||
            Has(Name, TEXT("JoinIp")) || Has(Name, TEXT("HostLan")) ||
            Has(Name, TEXT("ReplayLoad")) || Has(Name, TEXT("ReturnToPlanning")) ||
            Has(Name, TEXT("MatchResultReturn"));
    }
    bool IsDanger(const FString &Name)
    {
        return Has(Name, TEXT("Quit")) || Has(Name, TEXT("RemoveAction"));
    }

    void ThemeButton(UButton *Button, const FString &Name, const FLinearColor &Accent)
    {
        const bool bEasyOrCompact = Has(Name, TEXT("DifficultyEasy")) || Has(Name, TEXT("ArenaCompact"));
        const bool bNormalOrStandard = Has(Name, TEXT("DifficultyNormal")) || Has(Name, TEXT("ArenaStandard"));
        const bool bHardOrExpanded = Has(Name, TEXT("DifficultyHard")) || Has(Name, TEXT("ArenaExpanded"));
        const FLinearColor Tone = IsDanger(Name) || bHardOrExpanded ? AccentMagenta :
            bNormalOrStandard ? AccentAmber : bEasyOrCompact ? AccentCyan : Accent;
        const bool bPrimary = IsPrimary(Name) || IsDanger(Name) || bEasyOrCompact || bNormalOrStandard || bHardOrExpanded;
        FButtonStyle Style = Button->GetStyle();
        Style.SetNormal(Frame(bPrimary ? DimAccent(Tone, 0.22f) : Panel, bPrimary ? Tone : Separator, bPrimary ? 2.f : 1.f))
             .SetHovered(Frame(DimAccent(Tone, 0.20f), Tone, 2.f))
             .SetPressed(Frame(DimAccent(Tone, 0.37f), Tone, 2.f))
             .SetDisabled(Frame(Background, Separator))
             .SetNormalForeground(FSlateColor(TextPrimary))
             .SetHoveredForeground(FSlateColor(TextPrimary))
             .SetPressedForeground(FSlateColor(TextPrimary));
        Button->SetStyle(Style);
        Button->SetBackgroundColor(FLinearColor::White);
        Button->SetColorAndOpacity(FLinearColor::White);
    }

    void ThemeBorder(UBorder *Border, const FString &Name, const FLinearColor &Accent)
    {
        if (Has(Name, TEXT("Scrim")))
        {
            FLinearColor Tint = Background;
            Tint.A = 0.84f;
            Border->SetBrush(FSlateColorBrush(Tint));
            Border->SetBrushColor(FLinearColor::White);
            return;
        }
        if (Has(Name, TEXT("CRTGlassTint")))
        {
            FLinearColor Tint = AccentMagenta;
            Tint.A = 0.024f;
            Border->SetBrush(FSlateColorBrush(Tint));
            Border->SetBrushColor(FLinearColor::White);
            return;
        }
        if (Has(Name, TEXT("ShutdownLine")))
        {
            Border->SetBrush(FSlateColorBrush(Accent));
            Border->SetBrushColor(FLinearColor::White);
            return;
        }
        if (Border->GetBrushColor().A < 0.001f)
            return;
        const bool bOuter = Has(Name, TEXT("HUDBackground")) || Has(Name, TEXT("ScreenBackground"));
        const bool bBezel = Has(Name, TEXT("Bezel"));
        const bool bBar = Has(Name, TEXT("DeviceHeader")) || Has(Name, TEXT("StatusBar"));
        const bool bFrame = Has(Name, TEXT("ArenaFrame"));
        const bool bInset = Has(Name, TEXT("QueueFrame")) || Has(Name, TEXT("CommandsFrame"));
        const bool bIdentity = Has(Name, TEXT("IdentityPanel"));
        if (bOuter || bBezel)
            Border->SetBrush(FSlateColorBrush(bBezel ? Bezel : Background));
        else if (bBar)
            Border->SetBrush(Frame(Bezel, Separator));
        else if (bFrame)
            Border->SetBrush(Frame(Background, AccentCyan, 2.f));
        else if (bIdentity)
            Border->SetBrush(Frame(Background, AccentMagenta));
        else
            Border->SetBrush(Frame(bInset ? Background : Panel, DimAccent(Accent, 0.21f)));
        Border->SetBrushColor(FLinearColor::White);
    }

    void ThemeText(UTextBlock *Label, const FString &Name, const FLinearColor &Accent)
    {
        const bool bTitle = Has(Name, TEXT("Title")) || Has(Name, TEXT("MainTypewriter"));
        const bool bEyebrow = Has(Name, TEXT("Eyebrow"));
        const bool bTelemetry = Has(Name, TEXT("Stats")) || Has(Name, TEXT("Status")) ||
            Has(Name, TEXT("Slot")) || Has(Name, TEXT("Details")) || Has(Name, TEXT("Tagline"));
        const bool bMuted = Has(Name, TEXT("Subtitle")) || Has(Name, TEXT("Detail")) || Has(Name, TEXT("Hint"));
        const bool bPlayer = Has(Name, TEXT("PlayerTitle")) || Has(Name, TEXT("DockTitle")) || Has(Name, TEXT("CommandsTitle")) || Has(Name, TEXT("QueueTitle"));
        const int32 Size = FMath::Max(10, FMath::RoundToInt(Label->GetFont().Size));
        const bool bButtonLabel = Has(Name, TEXT("ButtonLabel"));
        FSlateFontInfo Font = bTitle || bButtonLabel ? AWUIFonts::Display(Size) : AWUIFonts::Mono(Size);
        Font.LetterSpacing = bTitle ? (Size > 60 ? 50 : 65) : (bEyebrow ? 80 : 15);
        Label->SetFont(Font);
        FLinearColor Color = bEyebrow ? AccentMagenta : bPlayer || bTelemetry ? Accent :
            bMuted ? TextSecondary : bTitle ? AccentCyan : TextPrimary;
        if (Has(Name, TEXT("MatchResultText")))
            Color = AccentAmber;
        Label->SetColorAndOpacity(FSlateColor(Color));
        if (bTitle)
        {
            Label->SetShadowOffset(FVector2D(1.f, 1.f));
            Label->SetShadowColorAndOpacity(FLinearColor(0.02f, 0.035f, 0.06f, 0.9f));
        }
    }
}

void AWUITheme::Apply(UWidgetTree *Tree, const FLinearColor &Accent)
{
    if (!Tree)
        return;
    Tree->ForEachWidget([&](UWidget *Widget)
    {
        if (!Widget)
            return;
        const FString Name = Widget->GetName();
        // The old blueprint has 64 full-width CRT borders; the native HUD now
        // renders a finer, low-opacity scanline layer. Retain layout, not colour.
        if (Has(Name, TEXT("CRTScanline")))
        {
            Widget->SetRenderOpacity(0.f);
            return;
        }
        if (UButton *Button = Cast<UButton>(Widget))
            ThemeButton(Button, Name, Accent);
        else if (UBorder *Border = Cast<UBorder>(Widget))
            ThemeBorder(Border, Name, Accent);
        else if (UTextBlock *Label = Cast<UTextBlock>(Widget))
            ThemeText(Label, Name, Accent);
        else if (UEditableTextBox *Edit = Cast<UEditableTextBox>(Widget))
        {
            FEditableTextBoxStyle Style = Edit->GetWidgetStyle();
            Style.SetBackgroundImageNormal(Frame(Background, Separator))
                 .SetBackgroundImageHovered(Frame(Panel, Accent))
                 .SetBackgroundImageFocused(Frame(Panel, AccentCyan, 2.f))
                 .SetBackgroundImageReadOnly(Frame(Background, Separator))
                 .SetForegroundColor(FSlateColor(TextPrimary))
                 .SetFocusedForegroundColor(FSlateColor(TextPrimary))
                 .SetReadOnlyForegroundColor(FSlateColor(TextSecondary));
            Style.TextStyle.SetFont(AWUIFonts::Mono(FMath::Max(12, FMath::RoundToInt(Style.TextStyle.Font.Size))));
            Edit->SetWidgetStyle(Style);
            Edit->SetForegroundColor(TextPrimary);
        }
        else if (UComboBoxString *Combo = Cast<UComboBoxString>(Widget))
        {
            FComboBoxStyle Style = Combo->GetWidgetStyle();
            FButtonStyle ComboButton = Style.ComboButtonStyle.ButtonStyle;
            ComboButton.SetNormal(Frame(Background, Separator)).SetHovered(Frame(Panel, AccentCyan))
                .SetPressed(Frame(DimAccent(Accent, 0.12f), AccentCyan))
                .SetNormalForeground(FSlateColor(TextPrimary)).SetHoveredForeground(FSlateColor(TextPrimary))
                .SetPressedForeground(FSlateColor(TextPrimary));
            Style.ComboButtonStyle.SetButtonStyle(ComboButton).SetMenuBorderBrush(Frame(Panel, AccentCyan));
            Style.ComboButtonStyle.DownArrowImage.TintColor = FSlateColor(AccentCyan);
            Combo->SetWidgetStyle(Style);
            FTableRowStyle Row = Combo->GetItemStyle();
            Row.SetEvenRowBackgroundBrush(FSlateColorBrush(Panel)).SetOddRowBackgroundBrush(FSlateColorBrush(Background))
                .SetTextColor(FSlateColor(TextPrimary)).SetSelectedTextColor(FSlateColor(TextPrimary));
            Combo->SetItemStyle(Row);
        }
        else if (UScrollBox *Scroll = Cast<UScrollBox>(Widget))
        {
            FScrollBarStyle Bar = Scroll->GetWidgetBarStyle();
            Bar.SetNormalThumbImage(Frame(DimAccent(Accent, 0.30f), Accent))
               .SetHoveredThumbImage(FSlateColorBrush(Accent))
               .SetDraggedThumbImage(FSlateColorBrush(AccentAmber))
               .SetVerticalBackgroundImage(FSlateColorBrush(Background))
               .SetHorizontalBackgroundImage(FSlateColorBrush(Background));
            Scroll->SetWidgetBarStyle(Bar);
        }
        else if (UImage *Image = Cast<UImage>(Widget))
        {
            // Never tint the live arena render target or image-based icons.
            if (Has(Name, TEXT("CRTGlassTint")))
            {
                FLinearColor Tint = AccentMagenta;
                Tint.A = 0.024f;
                Image->SetBrush(FSlateColorBrush(Tint));
                Image->SetColorAndOpacity(FLinearColor::White);
            }
            else if (Has(Name, TEXT("HUDBackground")))
            {
                Image->SetBrush(FSlateColorBrush(Background));
                Image->SetColorAndOpacity(FLinearColor::White);
            }
            else if (Has(Name, TEXT("ShutdownLine")))
                Image->SetColorAndOpacity(Accent);
        }
    });
}
