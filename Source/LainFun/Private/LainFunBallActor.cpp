#include "LainFunBallActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "LainFunSimSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ALainFunBallActor::ALainFunBallActor()
{
    PrimaryActorTick.bCanEverTick = false;

    RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
    SetRootComponent(RootScene);

    BallSphere = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallSphere"));
    BallSphere->SetupAttachment(RootScene);
    BallSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BallSphere->SetRelativeScale3D(FVector(0.24f));

    SpinStripe = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SpinStripe"));
    SpinStripe->SetupAttachment(BallSphere);
    SpinStripe->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SpinStripe->SetRelativeScale3D(FVector(1.04f, 0.22f, 1.04f));

    GroundShadow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GroundShadow"));
    GroundShadow->SetupAttachment(RootScene);
    GroundShadow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GroundShadow->CastShadow = false;
    GroundShadow->SetRelativeScale3D(FVector(0.32f, 0.32f, 0.01f));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

    if (SphereFinder.Succeeded()) BallSphere->SetStaticMesh(SphereFinder.Object);
    if (CylFinder.Succeeded())
    {
        SpinStripe->SetStaticMesh(CylFinder.Object);
        GroundShadow->SetStaticMesh(CylFinder.Object);
    }
    if (MatFinder.Succeeded()) BaseShapeMat = MatFinder.Object;
}

void ALainFunBallActor::BeginPlay()
{
    Super::BeginPlay();
    if (!BaseShapeMat) return;

    if (UMaterialInstanceDynamic* WhiteMat = UMaterialInstanceDynamic::Create(BaseShapeMat, this))
    {
        WhiteMat->SetVectorParameterValue(FName(TEXT("Color")), FLinearColor(0.98f, 0.98f, 0.99f, 1.0f));
        BallSphere->SetMaterial(0, WhiteMat);
    }
    if (UMaterialInstanceDynamic* DarkMat = UMaterialInstanceDynamic::Create(BaseShapeMat, this))
    {
        DarkMat->SetVectorParameterValue(FName(TEXT("Color")), FLinearColor(0.10f, 0.12f, 0.18f, 1.0f));
        SpinStripe->SetMaterial(0, DarkMat);
    }
    if (UMaterialInstanceDynamic* ShadowMat = UMaterialInstanceDynamic::Create(BaseShapeMat, this))
    {
        ShadowMat->SetVectorParameterValue(FName(TEXT("Color")), FLinearColor(0.02f, 0.05f, 0.02f, 1.0f));
        GroundShadow->SetMaterial(0, ShadowMat);
    }
}

void ALainFunBallActor::SyncFromSim(const lainfun::BallState& Ball, float DeltaSeconds)
{
    const FVector WorldPos = ULainFunSimSubsystem::SimToUnreal(Ball.pos);
    SetActorLocation(WorldPos);

    const FVector SpinAxis(Ball.spin.x, Ball.spin.y, Ball.spin.z);
    const float SpinMag = SpinAxis.Size();
    if (SpinMag > 0.05f && DeltaSeconds > 0.0f)
    {
        const FQuat DeltaQ(SpinAxis / SpinMag, SpinMag * DeltaSeconds);
        VisualSpinQuat = (DeltaQ * VisualSpinQuat).GetNormalized();
    }
    BallSphere->SetRelativeRotation(VisualSpinQuat);

    const float HeightCm = FMath::Max(0.0f, WorldPos.Z);
    const float ShadowScale = FMath::Clamp(0.32f + HeightCm / 1200.0f, 0.30f, 0.65f);
    GroundShadow->SetWorldLocation(FVector(WorldPos.X, WorldPos.Y, 2.2f));
    GroundShadow->SetRelativeScale3D(FVector(ShadowScale, ShadowScale, 0.01f));
}
