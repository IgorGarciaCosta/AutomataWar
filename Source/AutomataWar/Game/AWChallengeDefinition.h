#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AWMatchTypes.h"
#include "AWChallengeDefinition.generated.h"

/** Editor-authored balance data, independent from the strategy and renderer. */
UCLASS(BlueprintType)
class AUTOMATAWAR_API UAWChallengeDefinition : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Challenge")
    EAWMatchRuleType RuleType = EAWMatchRuleType::Evacuation;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Challenge", meta=(ClampMin="1", ClampMax="100"))
    int32 PlayerAPPercent = 80;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Challenge")
    EAWDifficulty OpponentDifficulty = EAWDifficulty::Normal;

    /** Target completed rounds for Survival. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Challenge", meta=(ClampMin="1", ClampMax="255"))
    int32 SurvivalRounds = 5;
};
