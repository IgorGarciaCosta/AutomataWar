/**
 * @file AWIsometricCamera.cpp
 * @brief Implementation of the isometric camera for arena viewing.
 */

#include "AWIsometricCamera.h"
#include "AWVisualTypes.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"

AAWIsometricCamera::AAWIsometricCamera()
{
    PrimaryActorTick.bCanEverTick = false;

    USceneComponent *Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Root);
    Camera->SetProjectionMode(ECameraProjectionMode::Orthographic);

    ArenaCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("ArenaCapture"));
    ArenaCapture->SetupAttachment(Root);
    ArenaCapture->ProjectionType = ECameraProjectionMode::Orthographic;
    ArenaCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
    ArenaCapture->bCaptureEveryFrame = true;
    ArenaCapture->bCaptureOnMovement = true;

    // Restrained analogue glow: retain a sharp arena image and readable pieces.
    FPostProcessSettings &PP = ArenaCapture->PostProcessSettings;
    // A fixed exposure prevents the dark deck from being lifted into daylight grey.
    PP.bOverride_AutoExposureMethod = true;
    PP.AutoExposureMethod = AEM_Manual;
    PP.bOverride_AutoExposureBias = true;
    PP.AutoExposureBias = 0.f;
    PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    PP.AutoExposureApplyPhysicalCameraExposure = false;
    PP.bOverride_BloomIntensity = true;
    PP.BloomIntensity = 0.18f;
    PP.bOverride_VignetteIntensity = true;
    PP.VignetteIntensity = 0.16f;
    PP.bOverride_ColorSaturation = true;
    PP.ColorSaturation = FVector4(0.94f, 0.99f, 1.03f, 1.f);
    ArenaCapture->PostProcessBlendWeight = 1.f;
}

void AAWIsometricCamera::FrameArena(int32 GridWidth, int32 GridHeight, float CellSize)
{
    const float ArenaWidth = GridWidth * CellSize;
    const float ArenaHeight = GridHeight * CellSize;
    const FVector Center(ArenaWidth * 0.5f, ArenaHeight * 0.5f, 0.f);
    const float ArenaSpan = FMath::Max(ArenaWidth, ArenaHeight);
    // Frame the complete decorated border at every grid dimension.
    const float FramingWidth = (ArenaSpan + 2.5f * CellSize) * 1.035f;

    // Blueprint component templates can retain older auto-exposure settings;
    // reapply the intended capture settings to the live instance after loading.
    FPostProcessSettings& PP = ArenaCapture->PostProcessSettings;
    PP.bOverride_AutoExposureMethod = true;
    PP.AutoExposureMethod = AEM_Manual;
    PP.bOverride_AutoExposureBias = true;
    PP.AutoExposureBias = 2.5f;
    PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    PP.AutoExposureApplyPhysicalCameraExposure = false;
    PP.bOverride_BloomIntensity = true;
    PP.BloomIntensity = 0.12f;
    ArenaCapture->PostProcessBlendWeight = 1.f;
    Camera->SetOrthoWidth(FramingWidth);
    ArenaCapture->OrthoWidth = FramingWidth;
    SetActorLocation(Center + FVector(0.f, 0.f, ArenaSpan * 0.5f));
    SetActorRotation(FRotator(-90.f, 0.f, 0.f));
    EnsureRenderTarget();
}

void AAWIsometricCamera::EnsureRenderTarget()
{
    if (ArenaRenderTarget)
        return;

    ArenaRenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("ArenaRenderTarget"));
    ArenaRenderTarget->ClearColor = FLinearColor::Black;
    ArenaRenderTarget->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8_SRGB;
    ArenaRenderTarget->InitAutoFormat(1024, 1024);
    ArenaRenderTarget->UpdateResourceImmediate(true);
    ArenaCapture->TextureTarget = ArenaRenderTarget;
}

