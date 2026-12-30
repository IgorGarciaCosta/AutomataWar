#include "AWWidgetBlueprintLibrary.h"
#include "AutomataWar/UI/AWUITypes.h"
#include "AutomataWar/Visual/AWArenaTheme.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Styling/CoreStyle.h"
#include "WidgetBlueprint.h"

bool UAWWidgetBlueprintLibrary::AuthorArenaSelection(UWidgetBlueprint* Blueprint)
{
    UWidgetTree* WidgetTree = GetWidgetTree(Blueprint);
    if (!WidgetTree)
        return false;
    Blueprint->Modify();
    WidgetTree->ForEachWidget([Blueprint](UWidget* Widget)
    {
        Blueprint->OnVariableRemoved(Widget->GetFName());
    });
    ClearWidgetTree(WidgetTree);
    UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ArenaSelectorRoot"));
    SetRootWidget(WidgetTree, Root);
    using namespace AWUIColors;

    int32 LabelIndex = 0;
    auto Text = [&](const FString &Value, int32 FontSize, const FLinearColor &Color, bool bDisplay = false)
    {
        UTextBlock *Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),
            *FString::Printf(TEXT("Arena%sLabel%d"), bDisplay ? TEXT("Display") : TEXT("Mono"), LabelIndex++));
        Label->SetText(FText::FromString(Value));
        Label->SetFont(FCoreStyle::GetDefaultFontStyle(bDisplay ? TEXT("Bold") : TEXT("Mono"), FontSize));
        Label->SetColorAndOpacity(FSlateColor(Color));
        Label->SetJustification(ETextJustify::Center);
        return Label;
    };
    auto Row = [&](UVerticalBox *Parent, UWidget *Child, float RowPadding = 4.f)
    {
        UVerticalBoxSlot *LayoutSlot = Parent->AddChildToVerticalBox(Child);
        LayoutSlot->SetPadding(FMargin(0.f,RowPadding));
        LayoutSlot->SetHorizontalAlignment(HAlign_Fill);
    };
    auto Column = [](UHorizontalBox *Parent,UWidget *Child)
    {
        UHorizontalBoxSlot *LayoutSlot = Parent->AddChildToHorizontalBox(Child);
        LayoutSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        LayoutSlot->SetPadding(FMargin(5.f,0.f));
        LayoutSlot->SetHorizontalAlignment(HAlign_Fill);
    };
    USizeBox *Frame = WidgetTree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(940.f);
    if (UCanvasPanel *Canvas = Cast<UCanvasPanel>(Root))
    {
        UCanvasPanelSlot *LayoutSlot = Canvas->AddChildToCanvas(Frame);
        LayoutSlot->SetAnchors(FAnchors(0.5f,0.5f));
        LayoutSlot->SetAlignment(FVector2D(0.5f,0.5f));
        LayoutSlot->SetAutoSize(true);
        LayoutSlot->SetPosition(FVector2D::ZeroVector);
    }
    else
        Root->AddChild(Frame);

    UBorder *Outer = WidgetTree->ConstructWidget<UBorder>();
    Outer->SetBrush(FSlateRoundedBoxBrush(Background, 5.f, Separator, 2.f));
    Outer->SetPadding(FMargin(22.f,15.f));
    Frame->SetContent(Outer);
    UVerticalBox *Layout = WidgetTree->ConstructWidget<UVerticalBox>();
    Outer->SetContent(Layout);
    Row(Layout,Text(TEXT("AW-80 // MATCH CONFIGURATION"),16,AccentMagenta));
    Row(Layout,Text(TEXT("SELECT ARENA"),44,AccentCyan,true));
    Row(Layout,Text(TEXT("01  //  BOARD DIMENSIONS"),17,TextSecondary));
    UHorizontalBox *Sizes = WidgetTree->ConstructWidget<UHorizontalBox>();
    Row(Layout,Sizes,7.f);
    const TCHAR *SizeWidgetNames[] = {TEXT("ArenaCompactButton"), TEXT("ArenaStandardButton"), TEXT("ArenaExpandedButton")};
    const TCHAR *SizeNames[] = {TEXT("COMPACT | 8 x 8"),TEXT("STANDARD | 16 x 16"),TEXT("EXPANDED | 32 x 32")};
    for (int32 I=0; I<3; ++I)
    {
        UButton *Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), FName(SizeWidgetNames[I]));
        SetWidgetIsVariable(Button, true);
        Button->SetContent(Text(SizeNames[I],18,TextPrimary,true));
        Column(Sizes,Button);
    }

    Row(Layout,Text(TEXT("02  //  VISUAL THEME"),17,TextSecondary),9.f);
    UHorizontalBox *Themes = WidgetTree->ConstructWidget<UHorizontalBox>();
    Row(Layout,Themes,6.f);
    const TCHAR *ThemeWidgetNames[] = {TEXT("ArenaIndustrialButton"), TEXT("ArenaHolographicButton"), TEXT("ArenaArcadeButton")};
    const TCHAR *ThemeNames[] = {TEXT("INDUSTRIAL HANGAR"),TEXT("HOLOGRAPHIC TERMINAL"),TEXT("ARCADE ARENA")};
    const TCHAR *Descriptions[] = {TEXT("GRAPHITE / AMBER"),TEXT("DARK GLASS / CYAN"),TEXT("VIOLET / NEON")};
    for (int32 I=0; I<3; ++I)
    {
        const UAWArenaThemeAsset* Art = UAWArenaThemeAsset::LoadTheme(static_cast<EAWArenaTheme>(I));
        const FAWArenaThemeStyle Style = Art ? Art->Style : UAWArenaThemeAsset::DefaultStyle(static_cast<EAWArenaTheme>(I));
        UButton *Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), FName(ThemeWidgetNames[I]));
        SetWidgetIsVariable(Button, true);
        UVerticalBox *Card = WidgetTree->ConstructWidget<UVerticalBox>();
        Button->SetContent(Card);
        Row(Card,Text(ThemeNames[I],16,TextPrimary,true),7.f);
        // Miniature schematic using the same theme palette as the world renderer.
        UBorder *Preview = WidgetTree->ConstructWidget<UBorder>();
        Preview->SetBrush(FSlateRoundedBoxBrush(Style.Surround,3.f,Style.Border,2.f));
        Preview->SetPadding(FMargin(13.f,8.f));
        UVerticalBox *Diagram = WidgetTree->ConstructWidget<UVerticalBox>();
        Preview->SetContent(Diagram);
        for (int32 Y=0;Y<4;++Y)
        {
            UHorizontalBox *Line = WidgetTree->ConstructWidget<UHorizontalBox>();
            Row(Diagram,Line,1.f);
            for (int32 X=0;X<6;++X)
            {
                UBorder *Tile = WidgetTree->ConstructWidget<UBorder>();
                bool bCover = (X==2 && Y==1)||(X==4 && Y==2)||(X==1 && Y==3);
                const FLinearColor Fill = bCover ? Style.Cover*1.75f : ((X+Y)%2 ? Style.FloorB : Style.FloorA);
                Tile->SetBrush(FSlateRoundedBoxBrush(Fill,1.f,bCover?Style.Accent:Style.Grid*0.5f,bCover?2.f:0.7f));
                USizeBox *Box = WidgetTree->ConstructWidget<USizeBox>();
                Box->SetHeightOverride(17.f);
                Box->SetWidthOverride(24.f);
                if (Art && Art->PreviewFloor && !bCover)
                {
                    UImage* Image = WidgetTree->ConstructWidget<UImage>();
                    Image->SetBrushFromTexture(Art->PreviewFloor.Get());
                    Box->SetContent(Image);
                }
                Tile->SetContent(Box);
                UHorizontalBoxSlot *LayoutSlot = Line->AddChildToHorizontalBox(Tile);
                LayoutSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                LayoutSlot->SetPadding(FMargin(1.f,0.f));
            }
        }
        Row(Card,Preview,4.f);
        Row(Card,Text(Descriptions[I],13,TextSecondary),6.f);
        Column(Themes,Button);
    }
    UTextBlock* SelectionSummary = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ArenaSelectionSummary"));
    SetWidgetIsVariable(SelectionSummary, true);
    SelectionSummary->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Mono"), 18));
    SelectionSummary->SetColorAndOpacity(FSlateColor(AccentCyan));
    SelectionSummary->SetJustification(ETextJustify::Center);
    Row(Layout,SelectionSummary,12.f);
    UHorizontalBox *Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
    Row(Layout,Actions,7.f);
    UButton *Back = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ArenaBackButton"));
    SetWidgetIsVariable(Back, true);
    Back->SetContent(Text(TEXT("BACK"),20,TextPrimary,true));
    Column(Actions,Back);
    UButton *Start = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ArenaStartButton"));
    SetWidgetIsVariable(Start, true);
    Start->SetContent(Text(TEXT("START MATCH  >>"),20,TextPrimary,true));
    Column(Actions,Start);
    auto Apply = [](UButton *Button,FLinearColor Tone)
    {
        FButtonStyle S = Button->GetStyle();
        S.SetNormal(FSlateRoundedBoxBrush(FMath::Lerp(Panel,Tone,0.2f),3.f,Tone,2.f));
        S.SetHovered(FSlateRoundedBoxBrush(FMath::Lerp(Panel,Tone,0.32f),3.f,Tone,2.f));
        S.SetPressed(FSlateRoundedBoxBrush(FMath::Lerp(Panel,Tone,0.44f),3.f,Tone,2.f));
        Button->SetStyle(S);
    };
    Apply(Back,Separator);
    Apply(Start,AccentCyan);
    // UE 5.9 requires persistent GUIDs even for non-variable designer widgets.
    WidgetTree->ForEachWidget([Blueprint](UWidget* Widget)
    {
        if (!Blueprint->WidgetVariableNameToGuidMap.Contains(Widget->GetFName()))
            Blueprint->OnVariableAdded(Widget->GetFName());
    });
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    return Blueprint->Status != BS_Error;
}
