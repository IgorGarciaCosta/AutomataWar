#pragma once

/**
 * @file AWIsometricCamera.h
 * @brief Fixed oblique camera actor framing the arena inside the HUD viewport.
 *
 * Supports perspective and orthographic projection with adaptive framing.
 * No player control; purely presentation. Set as view target at match start.
 */

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AWIsometricCamera.generated.h"

class UCameraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FAWArenaCRTSettings;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/**
 * @brief Camera providing a tilted tactical view of the arena.
 */
UCLASS(Blueprintable)
class AUTOMATAWAR_API AAWIsometricCamera : public AActor
{
    GENERATED_BODY()

public:
    AAWIsometricCamera();

    UCameraComponent *GetCameraComponent() const { return Camera; }

    /** Return the square arena feed consumed by the gameplay HUD. */
    UTextureRenderTarget2D *GetArenaRenderTarget() const { return ArenaRenderTarget; }

    static constexpr float PerspectiveFOV = 45.f;
    /** Frame the board more tightly than the entire procedural scenery ring. */
    static constexpr float CameraMarginCells = 2.8f;

    /** Calculate a square camera frame for the complete decorated arena. */
    static void CalculateArenaFrame(int32 GridWidth, int32 GridHeight, float CellSize, bool bPerspective,
                                    FVector& OutLocation, FRotator& OutRotation, float& OutOrthoWidth);

    /** Reposition to frame a grid of given dimensions. */
    void FrameArena(int32 GridWidth, int32 GridHeight, float CellSize);

    /** Apply the local CRT presentation for the selected visual theme. */
    void ConfigureArenaFilter(const FAWArenaCRTSettings& Settings);

protected:
    /** Enable perspective for this level camera; disable for tactical orthographic framing. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
    bool bPerspectiveView = true;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
    TObjectPtr<USceneCaptureComponent2D> ArenaCapture;

private:
    /** Allocate the transient square render target once per camera instance. */
    void EnsureRenderTarget();

    UPROPERTY(Transient)
    TObjectPtr<UTextureRenderTarget2D> ArenaRenderTarget;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> ActiveArenaFilterMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ArenaFilterInstance;
};
