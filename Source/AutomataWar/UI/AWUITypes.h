#pragma once

/**
 * @file AWUITypes.h
 * @brief Shared types, log category, and asset path constants for Automata War UI.
 */

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAutomataUI, Log, All);

/** Centralized soft-path references for optional UI assets. */
namespace AWUIAssets
{
    /** Project monospace font file, staged as loose content for Slate. */
    inline const TCHAR *MonoFontFile = TEXT("UI/Fonts/ShareTechMono-Regular.ttf");
    /** Project display font file, staged as loose content for Slate. */
    inline const TCHAR *DisplayFontFile = TEXT("UI/Fonts/Oxanium-SemiBold.ttf");
    /** Licensed seven-segment LCD font used by the Survival counter. */
    inline const TCHAR *DigitalFontFile = TEXT("UI/Fonts/DSEG7Classic-Regular.ttf");
    /** Optional imported project font asset path. */
    inline const TCHAR *MonoFontPath = TEXT("/Game/UI/Fonts/F_AWMono.F_AWMono");
    /** Engine fallback monospace font. */
    inline const TCHAR *FallbackMonoFontPath = TEXT("/Engine/EngineFonts/RobotoMono.RobotoMono");
    /** Error/rejection SFX. */
    inline const TCHAR *SFX_UIError = TEXT("/Game/Audio/SFX/S_UIError.S_UIError");
}

/** Font helpers backed by the project's licensed font files. */
namespace AWUIFonts
{
    /** Return Share Tech Mono at the requested point size. */
    AUTOMATAWAR_API FSlateFontInfo Mono(int32 Size);
    /** Return Oxanium SemiBold at the requested point size. */
    AUTOMATAWAR_API FSlateFontInfo Display(int32 Size);
    AUTOMATAWAR_API FSlateFontInfo Digital(int32 Size);
}

/** Color palette for the sci-fi tool aesthetic. */
namespace AWUIColors
{
    // Values are sRGB swatches converted to Slate's linear colour space.
    inline const FLinearColor Background = FLinearColor::FromSRGBColor(FColor(8, 11, 25));
    inline const FLinearColor Panel = FLinearColor::FromSRGBColor(FColor(19, 27, 47));
    inline const FLinearColor Bezel = FLinearColor::FromSRGBColor(FColor(30, 26, 48));
    inline const FLinearColor TextPrimary = FLinearColor::FromSRGBColor(FColor(224, 235, 247));
    inline const FLinearColor TextSecondary = FLinearColor::FromSRGBColor(FColor(141, 166, 196));
    inline const FLinearColor AccentCyan = FLinearColor::FromSRGBColor(FColor(92, 222, 244));
    inline const FLinearColor AccentMagenta = FLinearColor::FromSRGBColor(FColor(236, 113, 195));
    inline const FLinearColor AccentAmber = FLinearColor::FromSRGBColor(FColor(255, 195, 112));
    inline const FLinearColor AccentCoral = AccentAmber;
    inline const FLinearColor Separator = FLinearColor::FromSRGBColor(FColor(60, 80, 113));
    inline const FLinearColor ErrorRed = FLinearColor::FromSRGBColor(FColor(255, 114, 139));
    inline const FLinearColor SuccessGreen = AccentCyan;
    inline const FLinearColor &PlayerAccent(int32 Index) { return Index == 0 ? AccentCyan : AccentAmber; }
}
