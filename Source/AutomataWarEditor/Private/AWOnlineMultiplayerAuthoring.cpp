#include "AWWidgetBlueprintLibrary.h"
#include "AutomataWar/UI/AWHUDWidget.h"
#include "AutomataWar/UI/AWUITypes.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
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
    bool CompileOnlineWidgets(UWidgetBlueprint* BP)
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

    UWidget* GetDirectChildOf(UWidget* Widget, UPanelWidget* Parent)
    {
        while (Widget && Widget->GetParent() != Parent)
            Widget = Widget->GetParent();
        return Widget;
    }
}

bool UAWWidgetBlueprintLibrary::AuthorOnlineMultiplayer(UWidgetBlueprint* MainMenu, UWidgetBlueprint* Online, UWidgetBlueprint* HUD)
{
    if (!MainMenu || !Online || !HUD)
        return false;

    UWidgetTree* MenuTree = MainMenu->WidgetTree;
    UWidgetTree* HUDTree = HUD->WidgetTree;
    UButton* Local = Cast<UButton>(MenuTree->FindWidget(TEXT("LocalMatchButton")));
    UWidgetSwitcher* Switcher = Cast<UWidgetSwitcher>(HUDTree->FindWidget(TEXT("ScreenSwitcher")));
    if (!Local || !Switcher)
        return false;

    // Resolve the main menu's vertical list and network rows before editing it.
    UWidget* LocalRow = Local;
    UPanelWidget* Parent = LocalRow->GetParent();
    while (Parent && !Cast<UVerticalBox>(Parent))
    {
        LocalRow = Parent;
        Parent = LocalRow->GetParent();
    }
    if (!Parent)
        return false;

    const FName NetworkNames[] = {TEXT("HostLanButton"), TEXT("FindLanButton"), TEXT("JoinSessionButton"),
        TEXT("JoinIpButton"), TEXT("SessionComboBox"), TEXT("JoinIPField")};
    TSet<UWidget*> NetworkRows;
    if (!MenuTree->FindWidget(TEXT("OnlineMultiplayerButton")))
    {
        for (FName Name : NetworkNames)
        {
            UWidget* Row = GetDirectChildOf(MenuTree->FindWidget(Name), Parent);
            if (!Row || Row == LocalRow)
                return false;
            NetworkRows.Add(Row);
        }
        for (FName Name : {FName(TEXT("SinglePlayerButton")), FName(TEXT("ChallengesButton")),
            FName(TEXT("ReplayBrowserButton")), FName(TEXT("LanguageReferenceButton")), FName(TEXT("QuitButton"))})
        {
            if (NetworkRows.Contains(GetDirectChildOf(MenuTree->FindWidget(Name), Parent)))
                return false;
        }
    }
    const int32 OnlineIndex = static_cast<int32>(EAWScreen::OnlineMultiplayer);
    UWidget* ExistingOnline = HUDTree->FindWidget(TEXT("OnlineMultiplayerScreenWidget"));
    if ((!ExistingOnline && Switcher->GetNumWidgets() != OnlineIndex) ||
        (ExistingOnline && Switcher->GetWidgetAtIndex(OnlineIndex) != ExistingOnline))
        return false;

    // Author the new screen independently from the menu navigation.
    UWidgetTree* Tree = Online->WidgetTree;
    Online->Modify();
    if (Tree->RootWidget)
    {
        Tree->ForEachWidget([Online](UWidget* W) { Online->OnVariableRemoved(W->GetFName()); });
        ClearWidgetTree(Tree);
    }
    UCanvasPanel* Root = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("OnlineRoot"));
    SetRootWidget(Tree, Root);

    UBorder* Backdrop = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OnlineScreenBackground"));
    UCanvasPanelSlot* BG = Root->AddChildToCanvas(Backdrop);
    BG->SetAnchors(FAnchors(0, 0, 1, 1));
    BG->SetOffsets(FMargin(0));

    USizeBox* Frame = Tree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(940.f);
    UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Frame);
    Slot->SetAnchors(FAnchors(0.5f, 0.5f));
    Slot->SetAlignment(FVector2D(0.5f, 0.5f));
    Slot->SetAutoSize(true);
    Slot->SetPosition(FVector2D::ZeroVector);

    UBorder* Outer = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OnlineOuterFrame"));
    Outer->SetPadding(FMargin(24.f, 21.f));
    Frame->SetContent(Outer);
    UVerticalBox* Layout = Tree->ConstructWidget<UVerticalBox>();
    Outer->SetContent(Layout);

    auto Label = [&](const TCHAR* Name, const TCHAR* Value, int32 Size, bool bTitle = false,
        ETextJustify::Type Alignment = ETextJustify::Center)
    {
        UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
        Text->SetText(FText::FromString(Value));
        Text->SetFont(FCoreStyle::GetDefaultFontStyle(bTitle ? TEXT("Bold") : TEXT("Mono"), Size));
        Text->SetJustification(Alignment);
        return Text;
    };
    auto Row = [](UVerticalBox* Box, UWidget* Child, float Padding = 5.f)
    {
        UVerticalBoxSlot* RowSlot = Box->AddChildToVerticalBox(Child);
        RowSlot->SetPadding(FMargin(0, Padding));
        RowSlot->SetHorizontalAlignment(HAlign_Fill);
    };
    auto Column = [](UHorizontalBox* Box, UWidget* Child, float Weight)
    {
        UHorizontalBoxSlot* ColumnSlot = Box->AddChildToHorizontalBox(Child);
        FSlateChildSize Fill(ESlateSizeRule::Fill);
        Fill.Value = Weight;
        ColumnSlot->SetSize(Fill);
        ColumnSlot->SetPadding(FMargin(5.f, 0.f));
        ColumnSlot->SetVerticalAlignment(VAlign_Fill);
    };
    auto Action = [&](const TCHAR* Name, const TCHAR* Title)
    {
        UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
        SetWidgetIsVariable(Button, true);
        USizeBox* Size = Tree->ConstructWidget<USizeBox>();
        Size->SetMinDesiredHeight(52.f);
        FString LabelName = FString(Name) + TEXT("Label");
        Size->SetContent(Label(*LabelName, Title, 21, true));
        Button->SetContent(Size);
        return Button;
    };
    auto Section = [&](const TCHAR* Name)
    {
        UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
        Panel->SetPadding(FMargin(17.f, 13.f));
        UVerticalBox* Contents = Tree->ConstructWidget<UVerticalBox>();
        Panel->SetContent(Contents);
        Row(Layout, Panel, 8.f);
        return Contents;
    };

    Row(Layout, Label(TEXT("OnlineEyebrow"), TEXT("AW-80 // NETWORK TERMINAL"), 17));
    Row(Layout, Label(TEXT("OnlineTitle"), TEXT("ONLINE MULTIPLAYER"), 42, true));
    Row(Layout, Label(TEXT("OnlineSubtitle"), TEXT("CONNECT TO ANOTHER PLAYER VIA LAN OR DIRECT IP"), 16), 7.f);

    UVerticalBox* LAN = Section(TEXT("OnlineLanFrame"));
    Row(LAN, Label(TEXT("LanTitle"), TEXT("01 // LAN SESSION"), 19, true, ETextJustify::Left), 2.f);
    Row(LAN, Label(TEXT("LanDetail"), TEXT("Host a match or discover matches on your local network."), 15, false, ETextJustify::Left), 3.f);
    UHorizontalBox* HostFind = Tree->ConstructWidget<UHorizontalBox>();
    Row(LAN, HostFind, 7.f);
    Column(HostFind, Action(TEXT("HostLanButton"), TEXT("HOST LAN")), 1.f);
    Column(HostFind, Action(TEXT("FindLanButton"), TEXT("FIND LAN")), 1.f);
    Row(LAN, Label(TEXT("SessionSubtitle"), TEXT("AVAILABLE SESSIONS"), 14, false, ETextJustify::Left), 4.f);

    UHorizontalBox* SessionRow = Tree->ConstructWidget<UHorizontalBox>();
    Row(LAN, SessionRow, 5.f);
    UComboBoxString* Combo = Tree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("SessionComboBox"));
    SetWidgetIsVariable(Combo, true);
    Combo->SetContentPadding(FMargin(12.f, 6.f));
    Column(SessionRow, Combo, 3.f);
    Column(SessionRow, Action(TEXT("JoinSessionButton"), TEXT("JOIN")), 1.f);

    UVerticalBox* Direct = Section(TEXT("OnlineDirectFrame"));
    Row(Direct, Label(TEXT("DirectTitle"), TEXT("02 // DIRECT CONNECTION"), 19, true, ETextJustify::Left), 2.f);
    Row(Direct, Label(TEXT("DirectDetail"), TEXT("Connect to a known host by IP address."), 15, false, ETextJustify::Left), 3.f);
    UHorizontalBox* IPRow = Tree->ConstructWidget<UHorizontalBox>();
    Row(Direct, IPRow, 7.f);
    UEditableTextBox* IP = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("JoinIPField"));
    SetWidgetIsVariable(IP, true);
    IP->SetHintText(FText::FromString(TEXT("Enter host IP address")));
    FEditableTextBoxStyle IPStyle = IP->GetWidgetStyle();
    IPStyle.TextStyle.SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Mono"), 20));
    IP->SetWidgetStyle(IPStyle);
    Column(IPRow, IP, 3.f);
    Column(IPRow, Action(TEXT("JoinIpButton"), TEXT("CONNECT")), 1.f);
    Row(Layout, Action(TEXT("OnlineBackButton"), TEXT("BACK")), 9.f);

    if (!CompileOnlineWidgets(Online))
        return false;

    if (!MenuTree->FindWidget(TEXT("OnlineMultiplayerButton")))
    {
        MainMenu->Modify();
        for (UWidget* NetworkRow : NetworkRows)
        {
            MainMenu->OnVariableRemoved(NetworkRow->GetFName());
            UWidgetTree::ForWidgetAndChildren(NetworkRow, [MainMenu](UWidget* Widget)
            {
                MainMenu->OnVariableRemoved(Widget->GetFName());
            });
            if (!MenuTree->RemoveWidget(NetworkRow))
                return false;
        }
        UButton* Button = MenuTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("OnlineMultiplayerButton"));
        SetWidgetIsVariable(Button, true);
        Button->SetStyle(Local->GetStyle());
        UTextBlock* Text = MenuTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("OnlineMultiplayerButtonLabel"));
        Text->SetText(FText::FromString(TEXT("ONLINE MULTIPLAYER")));
        Text->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 20));
        Text->SetJustification(ETextJustify::Center);
        Button->SetContent(Text);
        UWidget* NewRow = Button;
        if (USizeBox* ReferenceSize = Cast<USizeBox>(LocalRow))
        {
            USizeBox* Wrapper = MenuTree->ConstructWidget<USizeBox>();
            if (ReferenceSize->GetHeightOverride() > 0.f)
                Wrapper->SetHeightOverride(ReferenceSize->GetHeightOverride());
            Wrapper->SetContent(Button);
            NewRow = Wrapper;
        }
        if (!Parent->InsertChildAt(Parent->GetChildIndex(LocalRow) + 1, NewRow, LocalRow->Slot) ||
            !CompileOnlineWidgets(MainMenu))
            return false;
    }

    if (!ExistingOnline)
    {
        HUD->Modify();
        UWidget* Screen = ConstructWidget(HUDTree, Online->GeneratedClass.Get(), TEXT("OnlineMultiplayerScreenWidget"));
        if (!Screen)
            return false;
        SetWidgetIsVariable(Screen, true);
        Switcher->AddChild(Screen);
    }
    return CompileOnlineWidgets(HUD);
}
