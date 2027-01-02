#include "AWWidgetBlueprintLibrary.h"
#include "AutomataWar/Game/AWMatchTypes.h"
#include "AutomataWar/UI/AWUITypes.h"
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

bool UAWWidgetBlueprintLibrary::AuthorDifficultySelection(UWidgetBlueprint* Blueprint)
{
    UWidgetTree* Tree = GetWidgetTree(Blueprint);
    if (!Tree)
        return false;

    // Validate all three textures before modifying the editable Blueprint.
    const TCHAR* Keys[] = {TEXT("Easy"), TEXT("Normal"), TEXT("Hard")};
    TArray<UTexture2D*> Illustrations;
    for (const TCHAR* Key : Keys)
    {
        const FString Path = FString::Printf(TEXT("/Game/UI/Textures/Difficulty/T_Difficulty%s.T_Difficulty%s"), Key, Key);
        UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path);
        if (!Texture)
            return false;
        Illustrations.Add(Texture);
    }
    Blueprint->Modify();
    Tree->ForEachWidget([Blueprint](UWidget* Widget)
    {
        Blueprint->OnVariableRemoved(Widget->GetFName());
    });
    ClearWidgetTree(Tree);

    using namespace AWUIColors;
    UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DifficultySelectorRoot"));
    SetRootWidget(Tree, Root);

    auto Label = [&](const FString& Name, const FString& Value, int32 Size, FLinearColor Color, bool bDisplay = false)
    {
        UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*Name));
        Text->SetText(FText::FromString(Value));
        Text->SetFont(FCoreStyle::GetDefaultFontStyle(bDisplay ? TEXT("Bold") : TEXT("Mono"), Size));
        Text->SetColorAndOpacity(FSlateColor(Color));
        Text->SetJustification(ETextJustify::Center);
        return Text;
    };
    auto Row = [](UVerticalBox* Parent, UWidget* Child, float Padding = 5.f)
    {
        UVerticalBoxSlot* Slot = Parent->AddChildToVerticalBox(Child);
        Slot->SetPadding(FMargin(0.f, Padding));
        Slot->SetHorizontalAlignment(HAlign_Fill);
    };
    auto Column = [](UHorizontalBox* Parent, UWidget* Child, float Gap)
    {
        UHorizontalBoxSlot* Slot = Parent->AddChildToHorizontalBox(Child);
        Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Slot->SetPadding(FMargin(Gap, 0.f));
        Slot->SetHorizontalAlignment(HAlign_Fill);
    };
    auto Style = [](UButton* Button, FLinearColor Tone)
    {
        FButtonStyle ButtonStyle = Button->GetStyle();
        ButtonStyle.SetNormal(FSlateRoundedBoxBrush(FMath::Lerp(Panel, Tone, 0.045f), 3.f, Tone, 2.f));
        ButtonStyle.SetHovered(FSlateRoundedBoxBrush(FMath::Lerp(Panel, Tone, 0.14f), 3.f, Tone, 3.f));
        ButtonStyle.SetPressed(FSlateRoundedBoxBrush(FMath::Lerp(Panel, Tone, 0.24f), 3.f, Tone, 3.f));
        Button->SetStyle(ButtonStyle);
    };

    USizeBox* Frame = Tree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(940.f);
    UCanvasPanelSlot* FrameSlot = Root->AddChildToCanvas(Frame);
    FrameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
    FrameSlot->SetAlignment(FVector2D(0.5f, 0.5f));
    FrameSlot->SetAutoSize(true);
    FrameSlot->SetPosition(FVector2D::ZeroVector);

    UBorder* Outer = Tree->ConstructWidget<UBorder>();
    Outer->SetBrush(FSlateRoundedBoxBrush(Background, 5.f, Separator, 2.f));
    Outer->SetPadding(FMargin(22.f, 20.f));
    Frame->SetContent(Outer);
    UVerticalBox* Layout = Tree->ConstructWidget<UVerticalBox>();
    Outer->SetContent(Layout);

    Row(Layout, Label(TEXT("SelectDifficultyEyebrow"), TEXT("AW-80 // SINGLE PLAYER"), 16, AccentMagenta));
    Row(Layout, Label(TEXT("SelectDifficultyTitle"), TEXT("SELECT DIFFICULTY"), 44, AccentCyan, true));
    Row(Layout, Label(TEXT("SelectDifficultySubtitle"), TEXT("CHOOSE YOUR STARTING AP AND OPPONENT AI"), 17, TextSecondary), 8.f);

    UHorizontalBox* Cards = Tree->ConstructWidget<UHorizontalBox>();
    Row(Layout, Cards, 9.f);
    const EAWDifficulty Difficulties[] = {EAWDifficulty::Easy, EAWDifficulty::Normal, EAWDifficulty::Hard};
    const TCHAR* Names[] = {TEXT("EASY"), TEXT("NORMAL"), TEXT("HARD")};
    const TCHAR* Profiles[] = {TEXT("BASIC AI"), TEXT("BALANCED AI"), TEXT("DEEP AI")};
    const FLinearColor Tones[] = {AccentCyan, AccentAmber, AccentMagenta};
    constexpr float IllustrationWidth = 234.f;
    constexpr float IllustrationHeight = 156.f;

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Difficulties); ++Index)
    {
        const FString Prefix = FString(TEXT("Difficulty")) + Keys[Index];
        const FLinearColor Tone = Tones[Index];
        const int32 AP = GetStartingActionPoints(Difficulties[Index]);

        UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), FName(*(Prefix + TEXT("Button"))));
        SetWidgetIsVariable(Button, true);
        Style(Button, Tone);
        Column(Cards, Button, 5.f);

        UBorder* Interior = Tree->ConstructWidget<UBorder>();
        Interior->SetBrushColor(FLinearColor::Transparent);
        Interior->SetPadding(FMargin(14.f, 12.f));
        Button->SetContent(Interior);
        UVerticalBox* Card = Tree->ConstructWidget<UVerticalBox>();
        Interior->SetContent(Card);

        Row(Card, Label(Prefix + TEXT("Title"), Names[Index], 28, Tone, true), 7.f);
        USizeBox* IllustrationBox = Tree->ConstructWidget<USizeBox>();
        IllustrationBox->SetWidthOverride(IllustrationWidth);
        IllustrationBox->SetHeightOverride(IllustrationHeight);
        Row(Card, IllustrationBox, 5.f);
        Cast<UVerticalBoxSlot>(IllustrationBox->Slot)->SetHorizontalAlignment(HAlign_Center);

        UImage* Illustration = Tree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*(Prefix + TEXT("Illustration"))));
        Illustration->SetBrushFromTexture(Illustrations[Index]);
        Illustration->SetVisibility(ESlateVisibility::HitTestInvisible);
        IllustrationBox->SetContent(Illustration);

        Row(Card, Label(Prefix + TEXT("Value"), FString::FromInt(AP), 42, TextPrimary, true), 3.f);
        Row(Card, Label(Prefix + TEXT("APLabel"), TEXT("STARTING AP"), 15, TextSecondary), 1.f);
        Row(Card, Label(Prefix + TEXT("Detail"), Profiles[Index], 17, Tone), 7.f);
    }

    UButton* Back = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("DifficultyBackButton"));
    SetWidgetIsVariable(Back, true);
    Back->SetContent(Label(TEXT("DifficultyBackButtonLabel"), TEXT("BACK"), 20, TextPrimary, true));
    Style(Back, Separator);
    Row(Layout, Back, 6.f);

    // UE 5.9 requires persistent GUIDs for each designer widget.
    Tree->ForEachWidget([Blueprint](UWidget* Widget)
    {
        if (!Blueprint->WidgetVariableNameToGuidMap.Contains(Widget->GetFName()))
            Blueprint->OnVariableAdded(Widget->GetFName());
    });
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    return Blueprint->Status != BS_Error;
}