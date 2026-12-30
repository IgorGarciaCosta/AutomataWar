#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AutomataWar/Game/AWMatchTypes.h"
#include "AWArenaSceneryComponent.generated.h"

class UAWArenaThemeAsset;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;

/** Normalized dimensions for the pure, presentation-only layout generator. */
struct FAWSceneryShape
{
    float RadiusCells = 0.4f;
    float HeightCells = 0.8f;
};

/** A placement in board-local cell coordinates, not a simulation cell. */
struct FAWSceneryPlacement
{
    int32 ShapeIndex = INDEX_NONE;
    FVector2D Position = FVector2D::ZeroVector;
    float RadiusCells = 0.f;
    float Yaw = 0.f;
};

/**
 * Decorative meshes beyond the arena walls. An independent seeded random stream
 * makes the scenery repeatable without consuming simulation RNG or affecting gameplay.
 */
UCLASS()
class AUTOMATAWAR_API UAWArenaSceneryComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UAWArenaSceneryComponent();

    /** Rebuild once per arena initialization; all previous instances are discarded. */
    void Rebuild(int32 Width, int32 Height, uint64 MatchSeed, EAWArenaTheme Theme,
                 const UAWArenaThemeAsset* Art, const UStaticMeshComponent* Terrain);

    /** Pure layout routine, independently exercised by automation tests. */
    static TArray<FAWSceneryPlacement> GenerateLayout(int32 Width, int32 Height, uint64 MatchSeed,
        EAWArenaTheme Theme, const TArray<FAWSceneryShape>& Shapes, float Density, int32 Maximum);

    /** Sample a projected triangle using barycentric coordinates (no collision queries). */
    static bool SampleTriangleHeight(const FVector& A, const FVector& B, const FVector& C,
                                    const FVector2D& Point, double& OutHeight);

    static constexpr float InnerClearanceCells = 2.48f;
    static constexpr float SeparationCells = 0.16f;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void ClearInstances();

    /** One render component per mesh; there is no actor or tick per decoration. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UInstancedStaticMeshComponent>> Instances;
};
