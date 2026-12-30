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


UAWArenaThemeAsset* UAWArenaThemeAsset::LoadTheme(EAWArenaTheme Theme)
{
    const TCHAR* Path = TEXT("/Game/Art/ArenaThemes/DA_Industrial.DA_Industrial");
    if (Theme == EAWArenaTheme::Holographic)
        Path = TEXT("/Game/Art/ArenaThemes/DA_Holographic.DA_Holographic");
    else if (Theme == EAWArenaTheme::Arcade)
        Path = TEXT("/Game/Art/ArenaThemes/DA_Arcade.DA_Arcade");
    return LoadObject<UAWArenaThemeAsset>(nullptr, Path);
}

int32 UAWArenaThemeAsset::FloorVariant(int32 X, int32 Y)
{
    // Stable spatial variation, independent of all gameplay random streams.
    const uint32 H = (uint32(X) * 73856093u) ^ (uint32(Y) * 19349663u);
    return ((H ^ (H >> 13)) % 5u) == 0u ? 1 : 0;
}

float UAWArenaThemeAsset::RemapSceneAnchor(float Anchor, float AuthoredSpan, float NewSpan)
{
    if (Anchor < 0.f) return Anchor;
    if (Anchor > AuthoredSpan) return NewSpan + Anchor - AuthoredSpan;
    return AuthoredSpan > 0.f ? Anchor * NewSpan / AuthoredSpan : Anchor;
}

TArray<FBox2D> UAWArenaThemeAsset::DressingBounds(int32 Width, int32 Height)
{
    const float W = Width, H = Height;
    TArray<FBox2D> Out;
    auto Add = [&Out](float X, float Y, float HalfX, float HalfY)
    {
        Out.Emplace(FVector2D(X-HalfX,Y-HalfY), FVector2D(X+HalfX,Y+HalfY));
    };
    // Four independent corner clusters, with room for a larger anchor and smaller companion.
    Add(-0.62f,-0.62f,0.58f,0.58f);
    Add(0.56f,-0.66f,0.42f,0.42f);
    Add(W+0.62f,-0.62f,0.58f,0.58f);
    Add(W+0.67f,0.52f,0.38f,0.38f);
    Add(-0.62f,H+0.62f,0.58f,0.58f);
    Add(-0.68f,H-0.56f,0.38f,0.38f);
    Add(W+0.62f,H+0.62f,0.58f,0.58f);
    Add(W-0.55f,H+0.66f,0.42f,0.42f);
    // A few asymmetric vignette points, never a repetitive object per cell.
    Add(W*0.28f,-0.65f,0.42f,0.42f);
    Add(W*0.72f,H+0.65f,0.42f,0.42f);
    if (Width >= 16 && Height >= 16)
    {
        Add(-0.64f,H*0.37f,0.45f,0.45f);
        Add(W+0.64f,H*0.65f,0.45f,0.45f);
    }
    return Out;
}
