#include "AWWidgetBlueprintLibrary.h"
#include "AutomataWar/UI/AWUITypes.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Styling/CoreStyle.h"
#include "WidgetBlueprint.h"

namespace
{
    bool CompileWidgets(UWidgetBlueprint* BP)
    {
        BP->WidgetTree->ForEachWidget([BP](UWidget* Widget)
        {
            if (!BP->WidgetVariableNameToGuidMap.Contains(Widget->GetFName()))
                BP->OnVariableAdded(Widget->GetFName());
        });
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
        FKismetEditorUtilities::CompileBlueprint(BP);
        return BP->Status != BS_Error;
    }
}

bool UAWWidgetBlueprintLibrary::AuthorChallenges(UWidgetBlueprint* MainMenu, UWidgetBlueprint* Challenges, UWidgetBlueprint* HUD)
{
    if (!MainMenu || !Challenges || !HUD)
        return false;
    using namespace AWUIColors;
    UWidgetTree* Tree = Challenges->WidgetTree;
    Challenges->Modify();
    if (Tree->RootWidget)
    {
        Tree->ForEachWidget([Challenges](UWidget* W) { Challenges->OnVariableRemoved(W->GetFName()); });
        ClearWidgetTree(Tree);
    }
    UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ChallengeRoot"));
    SetRootWidget(Tree, Root);
    UBorder* Backdrop = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ChallengeScreenBackground"));
    UCanvasPanelSlot* BGSlot = Root->AddChildToCanvas(Backdrop);
    BGSlot->SetAnchors(FAnchors(0,0,1,1));
    BGSlot->SetOffsets(FMargin(0));
    USizeBox* Frame = Tree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(940.f);
    UCanvasPanelSlot* FrameSlot = Root->AddChildToCanvas(Frame);
    FrameSlot->SetAnchors(FAnchors(0.5f,0.5f));
    FrameSlot->SetAlignment(FVector2D(0.5f,0.5f));
    FrameSlot->SetAutoSize(true);
    FrameSlot->SetPosition(FVector2D::ZeroVector);
    UBorder* Outer = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ChallengeOuterFrame"));
    Outer->SetPadding(FMargin(24.f,20.f));
    Frame->SetContent(Outer);
    UVerticalBox* Layout = Tree->ConstructWidget<UVerticalBox>();
    Outer->SetContent(Layout);
    auto Label = [&](const TCHAR* Name, const TCHAR* Value, int32 Size, bool bTitle = false)
    {
        UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Text->SetText(FText::FromString(Value));
        Text->SetFont(FCoreStyle::GetDefaultFontStyle(bTitle ? TEXT("Bold") : TEXT("Mono"), Size));
        Text->SetJustification(ETextJustify::Center);
        return Text;
    };
    auto Row = [](UVerticalBox* Box, UWidget* Child, float Padding = 5.f)
    {
        UVerticalBoxSlot* Slot = Box->AddChildToVerticalBox(Child);
        Slot->SetPadding(FMargin(0,Padding));
        Slot->SetHorizontalAlignment(HAlign_Fill);
    };
    Row(Layout, Label(TEXT("ChallengeEyebrow"), TEXT("AW-80 // MISSION ARCHIVE"), 17));
    Row(Layout, Label(TEXT("ChallengeTitle"), TEXT("SELECT CHALLENGE"), 42, true));
    Row(Layout, Label(TEXT("ChallengeSubtitle"), TEXT("CHOOSE A SPECIALIZED TACTICAL EXERCISE"), 16));
    const TCHAR* Keys[] = {TEXT("Evacuation"), TEXT("Recovery"), TEXT("Survival"), TEXT("Efficiency")};
    const TCHAR* Titles[] = {TEXT("EVACUATION"), TEXT("RECOVERY"), TEXT("SURVIVAL"), TEXT("EFFICIENCY")};
    const TCHAR* Details[] = {TEXT("Reach the extraction tile before your turn limit expires."),
        TEXT("Recover an artifact and return it to the designated base."),
        TEXT("Keep your unit operational for a set number of rounds."),
        TEXT("Complete an objective using a limited action-point budget.")};
    const TCHAR* Tags[] = {TEXT("01 // EXTRACTION"), TEXT("02 // RETRIEVAL"), TEXT("03 // ENDURANCE"), TEXT("04 // OPTIMIZATION")};
    for (int32 Y = 0; Y < 2; ++Y)
    {
        UHorizontalBox* Cards = Tree->ConstructWidget<UHorizontalBox>();
        Row(Layout, Cards, 7.f);
        for (int32 X = 0; X < 2; ++X)
        {
            const int32 I = 2*Y+X;
            const FString Key = FString(TEXT("Challenge")) + Keys[I];
            UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), FName(Key+TEXT("Button")));
            SetWidgetIsVariable(Button, true);
            UHorizontalBoxSlot* CardSlot = Cards->AddChildToHorizontalBox(Button);
            CardSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            CardSlot->SetPadding(FMargin(6.f, 0.f));
            USizeBox* Size = Tree->ConstructWidget<USizeBox>();
            Size->SetMinDesiredHeight(136.f);
            Button->SetContent(Size);
            UVerticalBox* Contents = Tree->ConstructWidget<UVerticalBox>();
            Size->SetContent(Contents);
            Row(Contents, Label(*(Key+TEXT("Eyebrow")), Tags[I], 14), 6.f);
            Row(Contents, Label(*(Key+TEXT("Title")), Titles[I], 28, true), 3.f);
            UTextBlock* Detail = Label(*(Key+TEXT("Detail")), Details[I], 17);
            Detail->SetWrapTextAt(378.f);
            Row(Contents, Detail, 8.f);
        }
    }
    UTextBlock* Status = Label(TEXT("ChallengeSelectionStatus"), TEXT("SELECT A CHALLENGE TYPE"), 18);
    SetWidgetIsVariable(Status, true);
    Row(Layout, Status, 9.f);
    UButton* Back = Tree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ChallengeBackButton"));
    SetWidgetIsVariable(Back, true);
    Back->SetContent(Label(TEXT("ChallengeBackButtonLabel"), TEXT("BACK"), 20, true));
    Row(Layout, Back);
    if (!CompileWidgets(Challenges))
        return false;

    UWidgetTree* MenuTree = MainMenu->WidgetTree;
    if (!MenuTree->FindWidget(TEXT("ChallengesButton")))
    {
        MainMenu->Modify();
        UButton* Single = Cast<UButton>(MenuTree->FindWidget(TEXT("SinglePlayerButton")));
        if (!Single)
            return false;
        UWidget* Reference = Single;
        UPanelWidget* Parent = Reference->GetParent();
        while (Parent && !Cast<UVerticalBox>(Parent))
        {
            Reference = Parent;
            Parent = Reference->GetParent();
        }
        if (!Parent)
            return false;
        UButton* Button = MenuTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ChallengesButton"));
        SetWidgetIsVariable(Button, true);
        Button->SetStyle(Single->GetStyle());
        UTextBlock* Text = MenuTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ChallengesButtonLabel"));
        Text->SetText(FText::FromString(TEXT("CHALLENGES")));
        Text->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 20));
        Text->SetJustification(ETextJustify::Center);
        Button->SetContent(Text);
        UWidget* NewRow = Button;
        if (USizeBox* ReferenceSize = Cast<USizeBox>(Reference))
        {
            USizeBox* Wrapper = MenuTree->ConstructWidget<USizeBox>();
            if (ReferenceSize->GetHeightOverride() > 0.f)
                Wrapper->SetHeightOverride(ReferenceSize->GetHeightOverride());
            Wrapper->SetContent(Button);
            NewRow = Wrapper;
        }
        if (!Parent->InsertChildAt(Parent->GetChildIndex(Reference)+1, NewRow, Reference->Slot))
            return false;
        if (!CompileWidgets(MainMenu))
            return false;
    }
    UWidgetTree* HUDTree = HUD->WidgetTree;
    if (!HUDTree->FindWidget(TEXT("ChallengeSelectionScreenWidget")))
    {
        HUD->Modify();
        UWidgetSwitcher* Switcher = Cast<UWidgetSwitcher>(HUDTree->FindWidget(TEXT("ScreenSwitcher")));
        if (!Switcher || Switcher->GetNumWidgets() != 6)
            return false;
        UWidget* Screen = ConstructWidget(HUDTree, Challenges->GeneratedClass.Get(), TEXT("ChallengeSelectionScreenWidget"));
        if (!Screen)
            return false;
        SetWidgetIsVariable(Screen, true);
        Switcher->AddChild(Screen);
        if (!CompileWidgets(HUD))
            return false;
    }
    return true;
}
