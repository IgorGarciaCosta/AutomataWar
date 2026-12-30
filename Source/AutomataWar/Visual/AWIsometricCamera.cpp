/**
 * @file AWIsometricCamera.cpp
 * @brief Implementation of the isometric camera for arena viewing.
 */

#include "AWIsometricCamera.h"
#include "AWVisualTypes.h"
#include "AWArenaTheme.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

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

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> CRTMaterial(
        TEXT("/Game/Materials/PostProcess/PPI_Old_TV.PPI_Old_TV"));
    if (CRTMaterial.Succeeded())
        ArenaFilterMaterial = CRTMaterial.Object;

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

void AAWIsometricCamera::CalculateArenaFrame(int32 GridWidth, int32 GridHeight, float CellSize, bool bPerspective,
                                             FVector& OutLocation, FRotator& OutRotation, float& OutOrthoWidth)
{
    const double ArenaWidth = GridWidth * CellSize;
    const double ArenaHeight = GridHeight * CellSize;
    // Include the board, its structural perimeter and a tighter decorative margin.
    const FVector Center(ArenaWidth * 0.5, ArenaHeight * 0.5, CellSize * 0.4);
    const FVector HalfExtents(ArenaWidth * 0.5 + CameraMarginCells * CellSize,
                              ArenaHeight * 0.5 + CameraMarginCells * CellSize, CellSize);

    // Lower the perspective camera's aim so the near edge no longer pulls
    // the projected board toward the bottom of the square display.
    const double ZOffset = bPerspective ? (FMath::Max(ArenaWidth, ArenaHeight) + 2.5 * CellSize) * 0.16 : 0.0;
    const FVector AimCenter = Center - FVector(0.0, 0.0, ZOffset);

    OutRotation = FRotator(-60.f, 0.f, 0.f);
    const FVector Right = OutRotation.RotateVector(FVector::RightVector);
    const FVector Up = OutRotation.RotateVector(FVector::UpVector);
    const FVector Forward = OutRotation.Vector();
    const auto ProjectedHalfExtent = [&HalfExtents](const FVector& Axis)
    {
        return FMath::Abs(Axis.X) * HalfExtents.X +
               FMath::Abs(Axis.Y) * HalfExtents.Y +
               FMath::Abs(Axis.Z) * HalfExtents.Z;
    };

    // Fit both projected dimensions to the square render target.
    const double HalfWidth = FMath::Max(ProjectedHalfExtent(Right), ProjectedHalfExtent(Up));
    OutOrthoWidth = static_cast<float>(2.0 * HalfWidth * 1.035);

    // The width controls zoom; distance keeps the entire arena in front.
    double Distance = FMath::Max(static_cast<double>(OutOrthoWidth) * 0.65,
                                ProjectedHalfExtent(Forward) + 2.0 * CellSize);
    if (bPerspective)
    {
        // In perspective a nearer corner projects larger. Solve for the
        // distance required by each corner against both square-frustum axes.
        const double TanHalfFOV = FMath::Tan(FMath::DegreesToRadians(PerspectiveFOV * 0.5));
        for (int32 X : {-1, 1})
            for (int32 Y : {-1, 1})
                for (int32 Z : {-1, 1})
                {
                    const FVector Offset(HalfExtents.X*X, HalfExtents.Y*Y, HalfExtents.Z*Z + ZOffset);
                    const double Radius = FMath::Max(FMath::Abs(FVector::DotProduct(Offset, Right)),
                                                      FMath::Abs(FVector::DotProduct(Offset, Up)));
                    const double Required = Radius * 1.035 / TanHalfFOV - FVector::DotProduct(Offset, Forward);
                    Distance = FMath::Max(Distance, Required);
                }
    }
    OutLocation = AimCenter - Forward * Distance;
}

void AAWIsometricCamera::FrameArena(int32 GridWidth, int32 GridHeight, float CellSize)
{
    FVector Location;
    FRotator Rotation;
    float FramingWidth;
    CalculateArenaFrame(GridWidth, GridHeight, CellSize, bPerspectiveView, Location, Rotation, FramingWidth);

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
    Camera->SetProjectionMode(bPerspectiveView ? ECameraProjectionMode::Perspective : ECameraProjectionMode::Orthographic);
    Camera->SetFieldOfView(PerspectiveFOV);
    Camera->SetAspectRatio(1.f);
    ArenaCapture->ProjectionType = bPerspectiveView ? ECameraProjectionMode::Perspective : ECameraProjectionMode::Orthographic;
    ArenaCapture->FOVAngle = PerspectiveFOV;
    Camera->SetOrthoWidth(FramingWidth);
    ArenaCapture->OrthoWidth = FramingWidth;
    SetActorLocation(Location);
    SetActorRotation(Rotation);
    EnsureRenderTarget();
}

void AAWIsometricCamera::ConfigureArenaFilter(EAWArenaTheme Theme)
{
    if (!ArenaFilterMaterial || !ArenaCapture)
        return;

    // Reuse exactly one blendable when changing themes, instead of stacking filters.
    if (!ArenaFilterInstance)
    {
        ArenaFilterInstance = UMaterialInstanceDynamic::Create(ArenaFilterMaterial, this);
        if (!ArenaFilterInstance)
            return;
        ArenaCapture->PostProcessSettings.WeightedBlendables.Array.Emplace(1.f, ArenaFilterInstance.Get());

        // Keep the classic phosphor stripes and a little analog noise, but avoid
        // the original demo's strong lens warping and color separation.
        ArenaFilterInstance->SetScalarParameterValue(TEXT("ChromaticAberrationOffset"), 0.0015f);
        ArenaFilterInstance->SetScalarParameterValue(TEXT("UVCurveIntensity"), 0.08f);
        ArenaFilterInstance->SetScalarParameterValue(TEXT("HumNoiseAmount"), 0.008f);
        ArenaFilterInstance->SetScalarParameterValue(TEXT("Stripes"), 480.f);
        ArenaFilterInstance->SetScalarParameterValue(TEXT("StripeSpeed"), 2.f);
    }

    // Subtle channel gains preserve team colors and the authored arena palette.
    FLinearColor Tint(1.06f, 1.01f, 0.93f, 0.f);
    switch (Theme)
    {
    case EAWArenaTheme::Holographic: Tint = FLinearColor(0.93f, 1.035f, 1.07f, 0.f); break;
    case EAWArenaTheme::Arcade: Tint = FLinearColor(1.045f, 0.94f, 1.06f, 0.f); break;
    default: break;
    }
    ArenaFilterInstance->SetVectorParameterValue(TEXT("ColorOffset"), Tint);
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

