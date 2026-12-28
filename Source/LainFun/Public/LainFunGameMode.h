#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "LainFunGameMode.generated.h"

class ALainFunPitchActor;
class ALainFunBallActor;
class ALainFunPlayerActor;
class ALainFunBroadcastCamera;

UCLASS()
class LAINFUN_API ALainFunMatchDirector : public AActor
{
    GENERATED_BODY()

public:
    ALainFunMatchDirector();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY()
    TObjectPtr<ALainFunPitchActor> PitchActor;

    UPROPERTY()
    TObjectPtr<ALainFunBallActor> BallActor;

    UPROPERTY()
    TArray<TObjectPtr<ALainFunPlayerActor>> PlayerActors;

    UPROPERTY()
    TObjectPtr<ALainFunBroadcastCamera> BroadcastCamera;

    FString LastHomeTeamId;
    FString LastAwayTeamId;

    void EnsureStadiumLighting();
    void RefreshTeamKitColors();
};

UCLASS()
class LAINFUN_API ALainFunGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ALainFunGameMode();

    virtual void StartPlay() override;
};
