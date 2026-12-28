#include "LainFunPlayerActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "LainFunSimSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ALainFunPlayerActor::ALainFunPlayerActor()
{
    PrimaryActorTick.bCanEverTick = false;

    RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
    SetRootComponent(RootScene);

    BodyTiltPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyTiltPivot"));
    BodyTiltPivot->SetupAttachment(RootScene);

    TorsoMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorsoMesh"));
    TorsoMesh->SetupAttachment(BodyTiltPivot);
    TorsoMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TorsoMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 82.0f));
    TorsoMesh->SetRelativeScale3D(FVector(0.46f, 0.56f, 1.15f));

    HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
    HeadMesh->SetupAttachment(BodyTiltPivot);
    HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeadMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 162.0f));
    HeadMesh->SetRelativeScale3D(FVector(0.34f));

    // Nose/chest directional arrow showing torso facing clearly from broadcast camera
    FacingArrowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FacingArrowMesh"));
    FacingArrowMesh->SetupAttachment(BodyTiltPivot);
    FacingArrowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FacingArrowMesh->SetRelativeLocation(FVector(36.0f, 0.0f, 96.0f));
    FacingArrowMesh->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
    FacingArrowMesh->SetRelativeScale3D(FVector(0.20f, 0.20f, 0.34f));

    // Dominant-foot kick indicator swinging during touches/passes/shots
    DominantFootMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DominantFootMesh"));
    DominantFootMesh->SetupAttachment(BodyTiltPivot);
    DominantFootMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DominantFootMesh->SetRelativeLocation(FVector(18.0f, 16.0f, 14.0f));
    DominantFootMesh->SetRelativeScale3D(FVector(0.32f, 0.14f, 0.14f));

    // Subtle ground ring highlighting Ball Owner / Match-Up / Shielding / 2nd-Man Press
    GroundRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GroundRingMesh"));
    GroundRingMesh->SetupAttachment(RootScene);
    GroundRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GroundRingMesh->CastShadow = false;
    GroundRingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 3.0f));
    GroundRingMesh->SetRelativeScale3D(FVector(0.95f, 0.95f, 0.015f));

    // Overhead cursor triangle/cone for 1P / 2P / 2nd-Man Press
    CursorMarkerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CursorMarkerMesh"));
    CursorMarkerMesh->SetupAttachment(RootScene);
    CursorMarkerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CursorMarkerMesh->CastShadow = false;
    CursorMarkerMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 228.0f));
    CursorMarkerMesh->SetRelativeRotation(FRotator(180.0f, 0.0f, 0.0f));
    CursorMarkerMesh->SetRelativeScale3D(FVector(0.28f, 0.28f, 0.34f));

    // Overhead stamina bar & kick power gauge (gold = normal, blue-violet = stunning!)
    StaminaBarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaminaBarMesh"));
    StaminaBarMesh->SetupAttachment(RootScene);
    StaminaBarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StaminaBarMesh->CastShadow = false;
    StaminaBarMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 198.0f));
    StaminaBarMesh->SetRelativeScale3D(FVector(0.06f, 0.85f, 0.06f));

    ChargeBarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChargeBarMesh"));
    ChargeBarMesh->SetupAttachment(RootScene);
    ChargeBarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ChargeBarMesh->CastShadow = false;
    ChargeBarMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 210.0f));
    ChargeBarMesh->SetRelativeScale3D(FVector(0.08f, 0.01f, 0.08f));
    ChargeBarMesh->SetVisibility(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

    if (CylFinder.Succeeded())
    {
        TorsoMesh->SetStaticMesh(CylFinder.Object);
        GroundRingMesh->SetStaticMesh(CylFinder.Object);
    }
    if (SphereFinder.Succeeded()) HeadMesh->SetStaticMesh(SphereFinder.Object);
    if (ConeFinder.Succeeded())
    {
        FacingArrowMesh->SetStaticMesh(ConeFinder.Object);
        CursorMarkerMesh->SetStaticMesh(ConeFinder.Object);
    }
    if (CubeFinder.Succeeded())
    {
        DominantFootMesh->SetStaticMesh(CubeFinder.Object);
        StaminaBarMesh->SetStaticMesh(CubeFinder.Object);
        ChargeBarMesh->SetStaticMesh(CubeFinder.Object);
    }
    if (MatFinder.Succeeded()) BaseShapeMat = MatFinder.Object;
}

void ALainFunPlayerActor::BeginPlay()
{
    Super::BeginPlay();
    if (!BaseShapeMat) return;

    TorsoMID = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
    if (TorsoMID)
    {
        TorsoMID->SetVectorParameterValue(FName(TEXT("Color")), KitPrimary);
        TorsoMesh->SetMaterial(0, TorsoMID);
    }

    if (UMaterialInstanceDynamic* HeadMID = UMaterialInstanceDynamic::Create(BaseShapeMat, this))
    {
        HeadMID->SetVectorParameterValue(FName(TEXT("Color")), FLinearColor(0.88f, 0.74f, 0.62f, 1.0f));
        HeadMesh->SetMaterial(0, HeadMID);
    }

    ArrowMID = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
    if (ArrowMID)
    {
        ArrowMID->SetVectorParameterValue(FName(TEXT("Color")), KitSecondary);
        FacingArrowMesh->SetMaterial(0, ArrowMID);
    }

    if (UMaterialInstanceDynamic* BootMID = UMaterialInstanceDynamic::Create(BaseShapeMat, this))
    {
        BootMID->SetVectorParameterValue(FName(TEXT("Color")), FLinearColor(0.95f, 0.35f, 0.12f, 1.0f));
        DominantFootMesh->SetMaterial(0, BootMID);
    }

    GroundRingMID = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
    if (GroundRingMID) GroundRingMesh->SetMaterial(0, GroundRingMID);

    CursorMID = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
    if (CursorMID) CursorMarkerMesh->SetMaterial(0, CursorMID);

    StaminaMID = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
    if (StaminaMID) StaminaBarMesh->SetMaterial(0, StaminaMID);

    ChargeMID = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
    if (ChargeMID) ChargeBarMesh->SetMaterial(0, ChargeMID);
}

void ALainFunPlayerActor::ConfigureIdentity(int32 InPlayerId, const FLinearColor& PrimaryKit, const FLinearColor& SecondaryKit, bool bIsGK)
{
    BoundPlayerId = InPlayerId;
    bGoalkeeper = bIsGK;
    KitPrimary = bIsGK ? (InPlayerId == 0 ? FLinearColor(0.95f, 0.62f, 0.08f, 1.0f) : FLinearColor(0.62f, 0.20f, 0.88f, 1.0f)) : PrimaryKit;
    KitSecondary = SecondaryKit;

    if (TorsoMID)
    {
        TorsoMID->SetVectorParameterValue(FName(TEXT("Color")), KitPrimary);
    }
    if (ArrowMID)
    {
        ArrowMID->SetVectorParameterValue(FName(TEXT("Color")), KitSecondary);
    }
}

void ALainFunPlayerActor::SyncFromSim(const lainfun::PlayerRuntimeState& State)
{
    SetActorHiddenInGame(!State.IsActiveOnPitch());
    if (!State.IsActiveOnPitch()) return;

    const FVector WorldPos = ULainFunSimSubsystem::SimToUnreal(State.pos);
    const float YawDeg = FMath::RadiansToDegrees(State.facingYaw);
    SetActorLocationAndRotation(WorldPos, FRotator(0.0f, YawDeg, 0.0f));

    // Apply live Center-of-Mass inertia tilt (pitch forward on sprint, roll laterally into turns!)
    const float PitchDeg = -FMath::RadiansToDegrees(State.leanPitch);
    const float RollDeg = FMath::RadiansToDegrees(State.leanRoll);
    BodyTiltPivot->SetRelativeRotation(FRotator(PitchDeg, 0.0f, RollDeg));

    // Dominant foot side (+Y = right foot, -Y = left foot) + live kick swing pulse
    const float FootY = (State.profile.foot == lainfun::PreferredFoot::Right) ? 18.0f : -18.0f;
    const float SwingX = 18.0f + State.kickLegSwing * 38.0f;
    const float SwingZ = 14.0f + State.kickLegSwing * 22.0f;
    DominantFootMesh->SetRelativeLocation(FVector(SwingX, FootY, SwingZ));

    // Ground ring feedback (white = ball carrier, cyan = Match-Up, gold = Shielding/2nd-Man Press)
    const bool bShowRing = State.hasBall || State.isMatchUp || State.isShielding || State.isSecondManPress;
    GroundRingMesh->SetVisibility(bShowRing);
    if (bShowRing && GroundRingMID)
    {
        FLinearColor RingCol(1.0f, 1.0f, 1.0f, 1.0f);
        if (State.isMatchUp) RingCol = FLinearColor(0.18f, 0.78f, 0.98f, 1.0f);
        else if (State.isShielding || State.isSecondManPress) RingCol = FLinearColor(0.98f, 0.80f, 0.12f, 1.0f);
        GroundRingMID->SetVectorParameterValue(FName(TEXT("Color")), RingCol);
    }

    // Overhead cursor (P1 cyan, P2 coral, 2nd-Man Press gold)
    const bool bShowCursor = State.isControlledByHuman || State.isSecondManPress;
    CursorMarkerMesh->SetVisibility(bShowCursor);
    if (bShowCursor && CursorMID)
    {
        FLinearColor CCol(0.12f, 0.82f, 1.0f, 1.0f);
        if (State.humanControllerIndex == 1) CCol = FLinearColor(1.0f, 0.36f, 0.30f, 1.0f);
        else if (State.isSecondManPress && !State.isControlledByHuman) CCol = FLinearColor(0.98f, 0.78f, 0.14f, 1.0f);
        CursorMID->SetVectorParameterValue(FName(TEXT("Color")), CCol);
    }

    // Overhead stamina bar (green -> yellow -> red)
    const float Stam = FMath::Clamp(State.stamina, 0.05f, 1.0f);
    StaminaBarMesh->SetRelativeScale3D(FVector(0.06f, 0.85f * Stam, 0.06f));
    if (StaminaMID)
    {
        const FLinearColor StamCol = (Stam > 0.50f)
            ? FLinearColor(0.16f, 0.82f, 0.34f, 1.0f)
            : (Stam > 0.25f ? FLinearColor(0.96f, 0.78f, 0.12f, 1.0f) : FLinearColor(0.92f, 0.20f, 0.18f, 1.0f));
        StaminaMID->SetVectorParameterValue(FName(TEXT("Color")), StamCol);
    }

    // Kick power charge bar (electric blue-violet for Stunning Kick, gold for regular/finesse)
    const bool bCharging = (State.chargePower > 0.05f);
    ChargeBarMesh->SetVisibility(bCharging);
    if (bCharging)
    {
        ChargeBarMesh->SetRelativeScale3D(FVector(0.08f, 0.95f * FMath::Clamp(State.chargePower, 0.05f, 1.0f), 0.08f));
        if (ChargeMID)
        {
            const FLinearColor ChgCol = State.chargeIsStunning
                ? FLinearColor(0.58f, 0.22f, 0.98f, 1.0f)
                : (State.chargeIsFinesse ? FLinearColor(0.15f, 0.88f, 0.65f, 1.0f) : FLinearColor(1.0f, 0.84f, 0.16f, 1.0f));
            ChargeMID->SetVectorParameterValue(FName(TEXT("Color")), ChgCol);
        }
    }
}
