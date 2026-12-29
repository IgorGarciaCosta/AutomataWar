#include "AWArenaTheme.h"

FAWArenaThemeStyle UAWArenaThemeAsset::DefaultStyle(EAWArenaTheme Theme)
{
    FAWArenaThemeStyle S;
    switch (Theme)
    {
    case EAWArenaTheme::Holographic:
        S.FloorA = FLinearColor(0.004f,0.013f,0.025f);
        S.FloorB = FLinearColor(0.006f,0.019f,0.032f);
        S.Surround = FLinearColor(0.006f,0.01f,0.022f);
        S.Grid = FLinearColor(0.03f,0.72f,0.95f);
        S.Border = FLinearColor(0.02f,0.62f,0.88f);
        S.Accent = FLinearColor(0.34f,0.88f,1.f);
        S.Cover = FLinearColor(0.012f,0.065f,0.095f);
        S.Fog = FLinearColor(0.01f,0.035f,0.065f);
        S.GridIntensity = 0.50f; S.BorderIntensity = 0.65f; S.GridHalfWidth = 0.55f;
        break;
    case EAWArenaTheme::Arcade:
        S.FloorA = FLinearColor(0.065f,0.018f,0.11f);
        S.FloorB = FLinearColor(0.025f,0.025f,0.08f);
        S.Surround = FLinearColor(0.035f,0.008f,0.055f);
        S.Grid = FLinearColor(0.28f,0.08f,0.58f);
        S.Border = FLinearColor(0.92f,0.04f,0.42f);
        S.Accent = FLinearColor(0.04f,0.92f,0.68f);
        S.Cover = FLinearColor(0.21f,0.055f,0.32f);
        S.Fog = FLinearColor(0.065f,0.008f,0.10f);
        S.GridIntensity = 0.28f; S.BorderIntensity = 0.83f; S.GridHalfWidth = 1.2f;
        break;
    default:
        S.FloorA = FLinearColor(0.045f,0.048f,0.052f);
        S.FloorB = FLinearColor(0.054f,0.058f,0.062f);
        S.Surround = FLinearColor(0.022f,0.025f,0.029f);
        S.Grid = FLinearColor(0.20f,0.25f,0.28f);
        S.Border = FLinearColor(0.95f,0.48f,0.075f);
        S.Accent = FLinearColor(0.72f,0.38f,0.09f);
        S.Cover = FLinearColor(0.075f,0.082f,0.09f);
        S.Fog = FLinearColor(0.035f,0.038f,0.045f);
        S.GridIntensity = 0.19f; S.BorderIntensity = 0.48f; S.GridHalfWidth = 0.6f;
        break;
    }
    return S;
}
