#include "LainFunGameMode.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "LainFunBallActor.h"
#include "LainFunBroadcastCamera.h"
#include "LainFunDebugOverlay.h"
#include "LainFunHUD.h"
#include "LainFunPitchActor.h"
#include "LainFunPlayerActor.h"
#include "LainFunPlayerController.h"
#include "LainFunSimSubsystem.h"

ALainFunMatchDirector::ALainFunMatchDirector()
{
    PrimaryActorTick.bCanEverTick = true;
}

void ALainFunMatchDirector::EnsureStadiumLighting()
{
    UWorld* World = GetWorld();
    if (!World) return;

    // Hide any built-in UE5 Template_Default floor meshes so our 105x68m turf never Z-fights
    TArray<AActor*> StaticMeshes;
    UGameplayStatics::GetAllActorsOfClass(World, AStaticMeshActor::StaticClass(), StaticMeshes);
    for (AActor* Actor : StaticMeshes)
    {
        if (Actor && (Actor->GetName().Contains(TEXT("Floor")) || Actor->GetName().Contains(TEXT("Plane"))))
        {
            Actor->SetActorHiddenInGame(true);
            Actor->SetActorEnableCollision(false);
        }
    }

    TArray<AActor*> ExistingLights;
    UGameplayStatics::GetAllActorsOfClass(World, ADirectionalLight::StaticClass(), ExistingLights);
    if (ExistingLights.IsEmpty())
    {
        ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0.0f, 0.0f, 3500.0f), FRotator(-52.0f, -35.0f, 0.0f));
        if (Sun && Sun->GetLightComponent())
        {
            Sun->GetLightComponent()->SetIntensity(8.0f);
        }
    }

    TArray<AActor*> ExistingSkies;
    UGameplayStatics::GetAllActorsOfClass(World, ASkyLight::StaticClass(), ExistingSkies);
    if (ExistingSkies.IsEmpty())
    {
        ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0.0f, 0.0f, 3800.0f), FRotator::ZeroRotator);
        if (Sky && Sky->GetLightComponent())
        {
            Sky->GetLightComponent()->bRealTimeCapture = true;
            Sky->GetLightComponent()->SetIntensity(1.25f);
        }
    }
}

void ALainFunMatchDirector::BeginPlay()
{
    Super::BeginPlay();

    UWorld* World = GetWorld();
    if (!World) return;
    ULainFunSimSubsystem* Sub = World->GetSubsystem<ULainFunSimSubsystem>();
    if (!Sub) return;

    EnsureStadiumLighting();

    // 1. Spawn procedural 105x68m pitch + chalk lines + goals
    PitchActor = World->SpawnActor<ALainFunPitchActor>(FVector::ZeroVector, FRotator::ZeroRotator);
    if (PitchActor)
    {
        PitchActor->BuildPitch(Sub->GetSim().Config());
    }

    // 2. Spawn spinning soccer ball
    BallActor = World->SpawnActor<ALainFunBallActor>(FVector(0.0f, 0.0f, 11.0f), FRotator::ZeroRotator);

    // 3. Spawn 22 procedural geometric players (0..10 Home, 11..21 Away)
    PlayerActors.Reserve(22);
    for (int32 i = 0; i < 22; ++i)
    {
        ALainFunPlayerActor* PA = World->SpawnActor<ALainFunPlayerActor>(FVector::ZeroVector, FRotator::ZeroRotator);
        PlayerActors.Add(PA);
    }
    RefreshTeamKitColors();

    // 4. Spawn Dynamic Wide broadcast camera & attach to local PlayerController
    BroadcastCamera = World->SpawnActor<ALainFunBroadcastCamera>(FVector(0.0f, 4850.0f, 2820.0f), FRotator(-30.0f, -90.0f, 0.0f));
    if (APlayerController* PC = World->GetFirstPlayerController())
    {
        PC->SetViewTarget(BroadcastCamera);
    }
}

void ALainFunMatchDirector::RefreshTeamKitColors()
{
    UWorld* World = GetWorld();
    if (!World) return;
    const ULainFunSimSubsystem* Sub = World->GetSubsystem<ULainFunSimSubsystem>();
    if (!Sub) return;

    const auto& Setup = Sub->GetActiveSetup();
    const FString HomeId = UTF8_TO_TCHAR(Setup.homeTeam.id.c_str());
    const FString AwayId = UTF8_TO_TCHAR(Setup.awayTeam.id.c_str());
    if (HomeId == LastHomeTeamId && AwayId == LastAwayTeamId) return;

    LastHomeTeamId = HomeId;
    LastAwayTeamId = AwayId;

    const FLinearColor HomePri(Setup.homeTeam.primaryColor[0], Setup.homeTeam.primaryColor[1], Setup.homeTeam.primaryColor[2], 1.0f);
    const FLinearColor HomeSec(Setup.homeTeam.secondaryColor[0], Setup.homeTeam.secondaryColor[1], Setup.homeTeam.secondaryColor[2], 1.0f);
    const FLinearColor AwayPri(Setup.awayTeam.primaryColor[0], Setup.awayTeam.primaryColor[1], Setup.awayTeam.primaryColor[2], 1.0f);
    const FLinearColor AwaySec(Setup.awayTeam.secondaryColor[0], Setup.awayTeam.secondaryColor[1], Setup.awayTeam.secondaryColor[2], 1.0f);

    for (int32 i = 0; i < PlayerActors.Num() && i < 22; ++i)
    {
        if (!PlayerActors[i]) continue;
        const bool bHome = (i < 11);
        const bool bGK = (i % 11 == 0);
        PlayerActors[i]->ConfigureIdentity(i, bHome ? HomePri : AwayPri, bHome ? HomeSec : AwaySec, bGK);
    }
}

void ALainFunMatchDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    UWorld* World = GetWorld();
    if (!World) return;
    ULainFunSimSubsystem* Sub = World->GetSubsystem<ULainFunSimSubsystem>();
    if (!Sub) return;

    RefreshTeamKitColors();

    lainfun::PlayerInputFrame P1Input{};
    lainfun::PlayerInputFrame P2Input{};
    if (ALainFunPlayerController* PC = Cast<ALainFunPlayerController>(World->GetFirstPlayerController()))
    {
        if (BroadcastCamera && PC->GetViewTarget() != BroadcastCamera)
        {
            PC->SetViewTarget(BroadcastCamera);
        }
        PC->SampleSimInputs(P1Input, P2Input);
    }

    Sub->TickSimulation(DeltaSeconds, P1Input, P2Input);

    const auto& Sim = Sub->GetSim();
    const auto& Players = Sim.Players();
    for (int32 i = 0; i < PlayerActors.Num() && i < 22; ++i)
    {
        if (PlayerActors[i])
        {
            PlayerActors[i]->SyncFromSim(Players[i]);
        }
    }

    if (BallActor)
    {
        BallActor->SyncFromSim(Sim.Ball(), DeltaSeconds);
    }

    if (BroadcastCamera)
    {
        BroadcastCamera->UpdateCamera(Sim.Ball(), DeltaSeconds);
    }

    FLainFunDebugOverlay::DrawOverlays(World, Sim, Sub->GetOverlayMode());
}

ALainFunGameMode::ALainFunGameMode()
{
    DefaultPawnClass = nullptr;
    PlayerControllerClass = ALainFunPlayerController::StaticClass();
    HUDClass = ALainFunHUD::StaticClass();
}

void ALainFunGameMode::StartPlay()
{
    Super::StartPlay();
    if (UWorld* World = GetWorld())
    {
        World->SpawnActor<ALainFunMatchDirector>(FVector::ZeroVector, FRotator::ZeroRotator);
    }
}
