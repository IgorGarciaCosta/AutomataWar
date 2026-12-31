#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AWRecoveryPresentationComponent.generated.h"
class UStaticMeshComponent;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
UCLASS()
class AUTOMATAWAR_API UAWRecoveryPresentationComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UAWRecoveryPresentationComponent();
    void Configure(FVector CellCenter, FLinearColor Accent, int32 X, int32 Y);
    void SetCollected(int32 X, int32 Y, int32 HP);
    void Clear();
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Function) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Artifact;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Ring;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> RingMaterial;
    FVector Center = FVector::ZeroVector;
    float Clock = 0.f;
    float Burst = 0.f;
    float BaseOffset = 0.f;
    int32 TargetX = INDEX_NONE, TargetY = INDEX_NONE;
    bool bCollected = false;
};
