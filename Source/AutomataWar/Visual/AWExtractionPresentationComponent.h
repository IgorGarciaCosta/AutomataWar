#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AWExtractionPresentationComponent.generated.h"

class AAWTankActor;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

/** Presentation-only extraction marker and victory sequence. */
UCLASS()
class AUTOMATAWAR_API UAWExtractionPresentationComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UAWExtractionPresentationComponent();
    void Configure(FVector CellCenter, FLinearColor ThemeAccent, float BeamHeight);
    void Clear();
    bool BeginAbduction(AAWTankActor* Tank);
    bool IsAbducting() const { return bPlaying; }
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Function) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Tile;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Beam;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> TileMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamMaterial;
    UPROPERTY(Transient) TObjectPtr<AAWTankActor> ExtractedTank;
    FVector Center = FVector::ZeroVector;
    FLinearColor Color = FLinearColor::White;
    FTransform OriginalTankTransform;
    float Height = 1600.f;
    float Elapsed = 0.f;
    float PulseTime = 0.f;
    bool bPlaying = false;
};
