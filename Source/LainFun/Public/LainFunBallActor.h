#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LainFunSimCore/BallPhysics.h"
#include "LainFunBallActor.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;

UCLASS()
class LAINFUN_API ALainFunBallActor : public AActor
{
    GENERATED_BODY()

public:
    ALainFunBallActor();

    virtual void BeginPlay() override;
    void SyncFromSim(const lainfun::BallState& Ball, float DeltaSeconds);

private:
    UPROPERTY()
    TObjectPtr<USceneComponent> RootScene;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> BallSphere;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> SpinStripe;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> GroundShadow;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BaseShapeMat;

    FQuat VisualSpinQuat = FQuat::Identity;
};
