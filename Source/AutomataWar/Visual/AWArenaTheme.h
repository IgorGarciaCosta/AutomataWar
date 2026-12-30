#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "AutomataWar/Game/AWMatchTypes.h"
#include "AWArenaTheme.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UTexture2D;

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

/** Tuning for the board-only CRT material; independent of simulation. */
USTRUCT(BlueprintType)
struct FAWArenaCRTSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TObjectPtr<UMaterialInterface> Material;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0"))
    float ChromaticAberrationOffset = 0.0015f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="1.0"))
    float Curvature = 0.08f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0"))
    float NoiseAmount = 0.008f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1.0"))
    float Scanlines = 480.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float ScanlineSpeed = 2.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FLinearColor Tint = FLinearColor::White;
};

/** An editor-selected low-poly mesh with a normalized footprint and height cap. */
USTRUCT(BlueprintType)
struct FAWArenaSceneryEntry
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> Mesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.08", ClampMax="0.95")) float RadiusCells = 0.40f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.10", ClampMax="2.0")) float MaxHeightCells = 1.10f;
};
/** Optional editor-authored override per theme, with native built-in presets. */
UCLASS(BlueprintType)
class AUTOMATAWAR_API UAWArenaThemeAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FAWArenaThemeStyle Style;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="CRT") FAWArenaCRTSettings CRT;
    // Authored resources: continuous surface and non-interactive perimeter art.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TObjectPtr<UMaterialInterface> FloorMaterialA;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TObjectPtr<UMaterialInterface> FloorMaterialB;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TObjectPtr<UMaterialInterface> DeckMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TObjectPtr<UMaterialInterface> CoverMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TObjectPtr<UMaterialInterface> DecorationMaterial;
    /** Optional perimeter decorations; disabled by default for a cleaner arena. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") bool bShowPerimeterDressing = false;
    /** Masked sprites distributed only outside the playable board. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TArray<TObjectPtr<UMaterialInterface>> DressingMaterials;
    /** Same cover cell, distinct approved decorative geometry. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TObjectPtr<UStaticMesh> CoverMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TObjectPtr<UStaticMesh> CoverAlternateMesh;
    UStaticMesh* CoverMeshForVariant(int32 Variant) const
    {
        const int32 Type = FMath::Abs(Variant) % 4;
        return (Type == 1 || Type == 2) && CoverAlternateMesh ? CoverAlternateMesh.Get() : CoverMesh.Get();
    }
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TObjectPtr<UTexture2D> PreviewFloor;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Art") TObjectPtr<UTexture2D> PreviewCover;
    /** Curated meshes for the seeded, collision-free exterior dressing generator. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scenery") TArray<FAWArenaSceneryEntry> SceneryEntries;
    /** Approximate number of pieces per Width + Height cells, bounded by MaxSceneryCount. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scenery", meta=(ClampMin="0.0", ClampMax="2.0")) float SceneryDensity = 0.65f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Scenery", meta=(ClampMin="0", ClampMax="64")) int32 MaxSceneryCount = 40;
    static FAWArenaThemeStyle DefaultStyle(EAWArenaTheme Theme);
    static UAWArenaThemeAsset* LoadTheme(EAWArenaTheme Theme);
    static int32 FloorVariant(int32 X, int32 Y);
    /** Keep exterior scene groups at an authored distance from the board edge. */
    static float RemapSceneAnchor(float Anchor, float AuthoredSpan, float NewSpan);
    /** Scenery sizes are increased uniformly without altering the source assets. */
    static constexpr float SceneryVisualScale = 1.5f;
    static constexpr float SceneMarginCells = 5.65f;
    /** Rectangles in cell units, deliberately outside the arena. */
    static TArray<FBox2D> DressingBounds(int32 Width, int32 Height);
};

/** Project-wide references to selected arena Data Assets. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Arena Themes"))
class AUTOMATAWAR_API UAWArenaThemeSettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere, Category="Themes")
    TSoftObjectPtr<UAWArenaThemeAsset> Industrial;
    UPROPERTY(Config, EditAnywhere, Category="Themes")
    TSoftObjectPtr<UAWArenaThemeAsset> Holographic;
    UPROPERTY(Config, EditAnywhere, Category="Themes")
    TSoftObjectPtr<UAWArenaThemeAsset> Arcade;
};
