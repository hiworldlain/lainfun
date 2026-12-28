#include "LainFunBroadcastCamera.h"

#include "Camera/CameraComponent.h"
#include "LainFunSimSubsystem.h"

ALainFunBroadcastCamera::ALainFunBroadcastCamera()
{
    PrimaryActorTick.bCanEverTick = false;

    RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
    SetRootComponent(RootScene);

    CameraComp = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComp"));
    CameraComp->SetupAttachment(RootScene);
    CameraComp->SetFieldOfView(42.0f);
}

void ALainFunBroadcastCamera::UpdateCamera(const lainfun::BallState& Ball, float DeltaSeconds)
{
    // Dynamic Wide framing: lead slightly ahead of ball velocity so attacking space is visible!
    const FVector BallPosCm = ULainFunSimSubsystem::SimToUnreal(Ball.pos);
    const FVector BallVelCm(Ball.vel.x * 100.0f, Ball.vel.y * 100.0f, 0.0f);
    const FVector TargetFocus(
        FMath::Clamp(BallPosCm.X + BallVelCm.X * 0.22f, -4300.0f, 4300.0f),
        FMath::Clamp(BallPosCm.Y * 0.45f, -1500.0f, 1500.0f),
        80.0f);

    const float Alpha = FMath::Clamp(DeltaSeconds * 5.2f, 0.0f, 1.0f);
    SmoothedFocus = FMath::Lerp(SmoothedFocus, TargetFocus, Alpha);

    // Camera stands on +Y near touchline looking toward -Y -> Screen Right = +X, Screen Up = -Y (exact WASD match!)
    const FVector CamPos(
        FMath::Clamp(SmoothedFocus.X * 0.84f, -3800.0f, 3800.0f),
        4850.0f + SmoothedFocus.Y * 0.35f,
        2820.0f);

    const FRotator LookRot = (SmoothedFocus - CamPos).Rotation();
    SetActorLocationAndRotation(CamPos, LookRot);
}
