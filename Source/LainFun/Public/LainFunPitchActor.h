#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunPitchActor.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UStaticMeshComponent;

UCLASS()
class LAINFUN_API ALainFunPitchActor : public AActor
{
    GENERATED_BODY()

public:
    ALainFunPitchActor();

    void BuildPitch(const lainfun::PhysicsConfig& Cfg);

private:
    UPROPERTY()
    TObjectPtr<USceneComponent> RootScene;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CylinderMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BaseShapeMat;

    UStaticMeshComponent* AddBoxPart(const FString& Name,
                                     const FVector& CenterCm,
                                     const FVector& SizeCm,
                                     const FLinearColor& Color);

    void AddLineSegment(const FString& Name,
                        const FVector2D& StartM,
                        const FVector2D& EndM,
                        float WidthM,
                        const FLinearColor& Color);

    void AddGoalFrame(float GoalX_M, float SignX, const lainfun::PhysicsConfig& Cfg);
};
