#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AutomataWar/Game/AWMatchTypes.h"
#include "AWArenaTheme.generated.h"

/** All arena art direction is data; it is never read by the simulation. */
USTRUCT(BlueprintType)
struct FAWArenaThemeStyle
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor FloorA = FLinearColor::Black;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor FloorB = FLinearColor::Black;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Surround = FLinearColor::Black;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Grid = FLinearColor::Black;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Border = FLinearColor::Black;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Accent = FLinearColor::Black;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Cover = FLinearColor::Black;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Fog = FLinearColor::Black;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float GridIntensity = 0.2f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float BorderIntensity = 0.4f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float GridHalfWidth = 0.7f;
};

/** Optional editor-authored override per theme, with native built-in presets. */
UCLASS(BlueprintType)
class AUTOMATAWAR_API UAWArenaThemeAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FAWArenaThemeStyle Style;
    static FAWArenaThemeStyle DefaultStyle(EAWArenaTheme Theme);
};
