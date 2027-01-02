#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "AutomataWar/Visual/AWArenaTheme.h"
#include "AutomataWar/Visual/TableObstacle.h"
#include "AutomataWar/UI/TableObstacleHealthWidget.h"
#include "AutomataWar/UI/AWScreenWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Components/TextBlock.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAWArenaCRTDataAssets, "AutomataWar.Visual.ArenaTheme.CRTDataAssets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAWArenaCRTDataAssets::RunTest(const FString& Parameters)
{
    const UAWArenaThemeAsset* Industrial = UAWArenaThemeAsset::LoadTheme(EAWArenaTheme::Industrial);
    const UAWArenaThemeAsset* Holographic = UAWArenaThemeAsset::LoadTheme(EAWArenaTheme::Holographic);
    const UAWArenaThemeAsset* Arcade = UAWArenaThemeAsset::LoadTheme(EAWArenaTheme::Arcade);
    if (!TestNotNull(TEXT("Industrial data asset"), Industrial) ||
        !TestNotNull(TEXT("Holographic data asset"), Holographic) ||
        !TestNotNull(TEXT("Arcade data asset"), Arcade))
        return false;

    for (const UAWArenaThemeAsset* Theme : {Industrial, Holographic, Arcade})
    {
        if (TestNotNull(TEXT("CRT material is authored"), Theme->CRT.Material.Get()))
            TestEqual(TEXT("CRT uses post processing"), static_cast<EMaterialDomain>(Theme->CRT.Material->GetMaterial()->MaterialDomain), MD_PostProcess);
        TestTrue(TEXT("Positive scanline frequency"), Theme->CRT.Scanlines > 0.f);
        TestTrue(TEXT("Curvature stays restrained"), Theme->CRT.Curvature >= 0.f && Theme->CRT.Curvature <= 0.1f);
    }
    TestTrue(TEXT("Industrial amber tint"), Industrial->CRT.Tint.R > Industrial->CRT.Tint.B);
    TestTrue(TEXT("Holographic cyan tint"), Holographic->CRT.Tint.B > Holographic->CRT.Tint.R);
    TestTrue(TEXT("Arcade magenta tint"), Arcade->CRT.Tint.R > Arcade->CRT.Tint.G && Arcade->CRT.Tint.B > Arcade->CRT.Tint.G);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAWDifficultySelectorWidgetTree, "AutomataWar.UI.Difficulty.AuthoredWidgetTree",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAWDifficultySelectorWidgetTree::RunTest(const FString& Parameters)
{
    UClass* Class = LoadClass<UAWDifficultyScreen>(nullptr,
        TEXT("/Game/UI/Screens/WBP_AWDifficultyScreen.WBP_AWDifficultyScreen_C"));
    UWidgetBlueprintGeneratedClass* Blueprint = Cast<UWidgetBlueprintGeneratedClass>(Class);
    if (!TestNotNull(TEXT("Difficulty selector Blueprint"), Blueprint))
        return false;

    UWidgetTree* Tree = Blueprint->GetWidgetTreeArchetype();
    if (!TestNotNull(TEXT("Difficulty selector layout"), Tree))
        return false;

    const EAWDifficulty Difficulties[] = {EAWDifficulty::Easy, EAWDifficulty::Normal, EAWDifficulty::Hard};
    const TCHAR* Names[] = {TEXT("Easy"), TEXT("Normal"), TEXT("Hard")};
    UHorizontalBox* CardRow = nullptr;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Difficulties); ++Index)
    {
        const FString Prefix = FString(TEXT("Difficulty")) + Names[Index];
        UButton* Button = Cast<UButton>(Tree->FindWidget(FName(*(Prefix + TEXT("Button")))));
        if (TestNotNull(TEXT("Selectable difficulty card"), Button))
        {
            UHorizontalBox* Row = Cast<UHorizontalBox>(Button->GetParent());
            TestNotNull(TEXT("Card is in horizontal layout"), Row);
            if (Index == 0)
                CardRow = Row;
            else
                TestTrue(TEXT("Cards share the same row"), CardRow == Row);
        }
        UTextBlock* Value = Cast<UTextBlock>(Tree->FindWidget(FName(*(Prefix + TEXT("Value")))));
        if (TestNotNull(TEXT("Card displays AP"), Value))
            TestEqual(TEXT("AP matches match rules"), Value->GetText().ToString(),
                FString::FromInt(GetStartingActionPoints(Difficulties[Index])));
        TestNotNull(TEXT("Context-specific detail"), Cast<UTextBlock>(Tree->FindWidget(FName(*(Prefix + TEXT("Detail"))))));
        UImage* Art = Cast<UImage>(Tree->FindWidget(FName(*(Prefix + TEXT("Illustration")))));
        if (TestNotNull(TEXT("Difficulty illustration"), Art))
        {
            UTexture2D* Texture = Cast<UTexture2D>(Art->GetBrush().GetResourceObject());
            if (TestNotNull(TEXT("Illustration uses a texture asset"), Texture))
                TestEqual(TEXT("Correct difficulty artwork"), Texture->GetName(), FString(TEXT("T_Difficulty")) + Names[Index]);
        }
    }
    TestNotNull(TEXT("Back navigation"), Cast<UButton>(Tree->FindWidget(TEXT("DifficultyBackButton"))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAWArenaSelectorWidgetTree, "AutomataWar.UI.ArenaSelection.AuthoredWidgetTree",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAWArenaSelectorWidgetTree::RunTest(const FString& Parameters)
{
    UClass* Class = LoadClass<UAWArenaSelectionScreen>(nullptr,
        TEXT("/Game/UI/Screens/WBP_AWArenaSelectionScreen.WBP_AWArenaSelectionScreen_C"));
    UWidgetBlueprintGeneratedClass* BlueprintClass = Cast<UWidgetBlueprintGeneratedClass>(Class);
    if (!TestNotNull(TEXT("Authored arena selector Blueprint"), BlueprintClass))
        return false;
    UWidgetTree* Tree = BlueprintClass->GetWidgetTreeArchetype();
    if (!TestNotNull(TEXT("Blueprint owns its layout"), Tree))
        return false;
    for (const TCHAR* Name : {TEXT("ArenaCompactButton"), TEXT("ArenaStandardButton"), TEXT("ArenaExpandedButton"),
                              TEXT("ArenaIndustrialButton"), TEXT("ArenaHolographicButton"), TEXT("ArenaArcadeButton"),
                              TEXT("ArenaBackButton"), TEXT("ArenaStartButton")})
        TestNotNull(Name, Cast<UButton>(Tree->FindWidget(FName(Name))));
    TestNotNull(TEXT("Selection summary"), Cast<UTextBlock>(Tree->FindWidget(FName(TEXT("ArenaSelectionSummary")))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAWChallengeSelectorWidgetTree, "AutomataWar.UI.Challenges.AuthoredWidgetTree",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAWChallengeSelectorWidgetTree::RunTest(const FString& Parameters)
{
    UClass* Class = LoadClass<UAWChallengeSelectionScreen>(nullptr,
        TEXT("/Game/UI/Screens/WBP_AWChallengeSelectionScreen.WBP_AWChallengeSelectionScreen_C"));
    UWidgetBlueprintGeneratedClass* Blueprint = Cast<UWidgetBlueprintGeneratedClass>(Class);
    if (!TestNotNull(TEXT("Challenge selector Blueprint"), Blueprint))
        return false;
    UWidgetTree* Tree = Blueprint->GetWidgetTreeArchetype();
    if (!TestNotNull(TEXT("Challenge selector layout"), Tree))
        return false;
    for (const TCHAR* Name : {TEXT("ChallengeEvacuationButton"), TEXT("ChallengeRecoveryButton"),
                              TEXT("ChallengeSurvivalButton"), TEXT("ChallengeEfficiencyButton"),
                              TEXT("ChallengeBackButton")})
        TestNotNull(Name, Cast<UButton>(Tree->FindWidget(FName(Name))));
    TestNotNull(TEXT("Selection status"), Cast<UTextBlock>(Tree->FindWidget(TEXT("ChallengeSelectionStatus"))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAWObstacleBlueprintRedirects, "AutomataWar.Visual.Obstacles.BlueprintRedirects",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAWObstacleBlueprintRedirects::RunTest(const FString& Parameters)
{
    UClass* ActorBlueprint = LoadClass<ATableObstacle>(nullptr,
        TEXT("/Game/Blueprints/BP_TableObstable.BP_TableObstable_C"));
    UClass* HealthBlueprint = LoadClass<UTableObstacleHealthWidget>(nullptr,
        TEXT("/Game/UI/WBP_TableObstableHealth.WBP_TableObstableHealth_C"));
    TestNotNull(TEXT("Original obstacle asset resolves renamed actor"), ActorBlueprint);
    TestNotNull(TEXT("Original health widget resolves renamed class"), HealthBlueprint);
    return true;
}

#endif
