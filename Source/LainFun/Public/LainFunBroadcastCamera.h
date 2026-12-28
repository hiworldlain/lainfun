#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LainFunSimCore/BallPhysics.h"
#include "LainFunBroadcastCamera.generated.h"

class UCameraComponent;

UCLASS()
class LAINFUN_API ALainFunBroadcastCamera : public AActor
{
    GENERATED_BODY()

public:
    ALainFunBroadcastCamera();

    // Smooth eFootball Dynamic Wide broadcast camera tracking ball & velocity lead
    void UpdateCamera(const lainfun::BallState& Ball, float DeltaSeconds);

private:
    UPROPERTY()
    TObjectPtr<USceneComponent> RootScene;

    UPROPERTY()
    TObjectPtr<UCameraComponent> CameraComp;

    FVector SmoothedFocus = FVector::ZeroVector;
};
