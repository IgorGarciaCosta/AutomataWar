#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "AutomataWar/UI/AWHUDWidget.h"
#include "AutomataWar/UI/AWScreenWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/WidgetSwitcher.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAWOnlineMultiplayerWidgetTree, "AutomataWar.UI.OnlineMultiplayer.AuthoredWidgetTree",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAWOnlineMultiplayerWidgetTree::RunTest(const FString& Parameters)
{
    auto LoadTree = [](const TCHAR* ClassPath)
    {
        UWidgetBlueprintGeneratedClass* Class = Cast<UWidgetBlueprintGeneratedClass>(LoadClass<UUserWidget>(nullptr, ClassPath));
        return Class ? Class->GetWidgetTreeArchetype() : nullptr;
    };
    UWidgetTree* Main = LoadTree(TEXT("/Game/UI/Screens/WBP_AWMainMenuScreen.WBP_AWMainMenuScreen_C"));
    UWidgetTree* Online = LoadTree(TEXT("/Game/UI/Screens/WBP_AWOnlineMultiplayerScreen.WBP_AWOnlineMultiplayerScreen_C"));
    UWidgetTree* HUD = LoadTree(TEXT("/Game/UI/WBP_AWHUD.WBP_AWHUD_C"));
    if (!TestNotNull(TEXT("Main menu"), Main) || !TestNotNull(TEXT("Online screen"), Online) ||
        !TestNotNull(TEXT("HUD"), HUD))
        return false;

    TestNotNull(TEXT("Online navigation"), Cast<UButton>(Main->FindWidget(TEXT("OnlineMultiplayerButton"))));
    TestNotNull(TEXT("Offline Local Versus retained"), Cast<UButton>(Main->FindWidget(TEXT("LocalMatchButton"))));
    for (const TCHAR* Name : {TEXT("HostLanButton"), TEXT("FindLanButton"), TEXT("JoinSessionButton"), TEXT("JoinIpButton")})
    {
        TestNull(Name, Main->FindWidget(Name));
        TestNotNull(Name, Cast<UButton>(Online->FindWidget(Name)));
    }
    TestNull(TEXT("Main no session selector"), Main->FindWidget(TEXT("SessionComboBox")));
    TestNull(TEXT("Main no direct-IP input"), Main->FindWidget(TEXT("JoinIPField")));
    TestNotNull(TEXT("Session selector"), Cast<UComboBoxString>(Online->FindWidget(TEXT("SessionComboBox"))));
    TestNotNull(TEXT("Direct-IP input"), Cast<UEditableTextBox>(Online->FindWidget(TEXT("JoinIPField"))));
    TestNotNull(TEXT("Back action"), Cast<UButton>(Online->FindWidget(TEXT("OnlineBackButton"))));
    UWidgetSwitcher* Switcher = Cast<UWidgetSwitcher>(HUD->FindWidget(TEXT("ScreenSwitcher")));
    if (TestNotNull(TEXT("Screen switcher"), Switcher))
    {
        TestEqual(TEXT("Screen count"), Switcher->GetNumWidgets(), static_cast<int32>(EAWScreen::OnlineMultiplayer) + 1);
        TestNotNull(TEXT("Online screen at appended index"), Cast<UAWOnlineMultiplayerScreen>(
            Switcher->GetWidgetAtIndex(static_cast<int32>(EAWScreen::OnlineMultiplayer))));
    }
    return true;
}

#endif
