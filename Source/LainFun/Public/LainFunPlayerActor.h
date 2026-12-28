#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunPlayerActor.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS()
class LAINFUN_API ALainFunPlayerActor : public AActor
{
    GENERATED_BODY()

public:
    ALainFunPlayerActor();

    virtual void BeginPlay() override;

    void ConfigureIdentity(int32 InPlayerId, const FLinearColor& PrimaryKit, const FLinearColor& SecondaryKit, bool bIsGK);
    void SyncFromSim(const lainfun::PlayerRuntimeState& State);

private:
    UPROPERTY()
    TObjectPtr<USceneComponent> RootScene;

    UPROPERTY()
    TObjectPtr<USceneComponent> BodyTiltPivot;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> TorsoMesh;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> HeadMesh;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> FacingArrowMesh;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> DominantFootMesh;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> GroundRingMesh;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> CursorMarkerMesh;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> StaminaBarMesh;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> ChargeBarMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BaseShapeMat;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> TorsoMID;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> ArrowMID;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> GroundRingMID;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> CursorMID;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> StaminaMID;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> ChargeMID;

    int32 BoundPlayerId = 0;
    FLinearColor KitPrimary = FLinearColor::Blue;
    FLinearColor KitSecondary = FLinearColor::White;
    bool bGoalkeeper = false;
};
