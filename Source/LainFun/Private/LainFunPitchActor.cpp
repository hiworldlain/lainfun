#include "LainFunPitchActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ALainFunPitchActor::ALainFunPitchActor()
{
    PrimaryActorTick.bCanEverTick = false;
    RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
    SetRootComponent(RootScene);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeFinder.Succeeded()) CubeMesh = CubeFinder.Object;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylFinder.Succeeded()) CylinderMesh = CylFinder.Object;

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (MatFinder.Succeeded()) BaseShapeMat = MatFinder.Object;
}

UStaticMeshComponent* ALainFunPitchActor::AddBoxPart(const FString& Name,
                                                     const FVector& CenterCm,
                                                     const FVector& SizeCm,
                                                     const FLinearColor& Color)
{
    UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, *Name);
    Comp->SetupAttachment(RootScene);
    if (CubeMesh) Comp->SetStaticMesh(CubeMesh);
    Comp->SetRelativeLocation(CenterCm);
    // Engine BasicShapes/Cube is 100x100x100 cm
    Comp->SetRelativeScale3D(SizeCm / 100.0f);
    Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Comp->CastShadow = (CenterCm.Z > 10.0f);

    if (BaseShapeMat)
    {
        UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
        if (MID)
        {
            MID->SetVectorParameterValue(FName(TEXT("Color")), Color);
            Comp->SetMaterial(0, MID);
        }
    }

    Comp->RegisterComponent();
    return Comp;
}

void ALainFunPitchActor::AddLineSegment(const FString& Name,
                                        const FVector2D& StartM,
                                        const FVector2D& EndM,
                                        float WidthM,
                                        const FLinearColor& Color)
{
    const FVector2D Mid = (StartM + EndM) * 0.5f;
    const FVector2D Diff = EndM - StartM;
    const float LenM = Diff.Size();
    if (LenM < 0.01f) return;

    const float YawDeg = FMath::RadiansToDegrees(FMath::Atan2(Diff.Y, Diff.X));
    UStaticMeshComponent* Comp = AddBoxPart(
        Name,
        FVector(Mid.X * 100.0f, Mid.Y * 100.0f, 1.4f),
        FVector(LenM * 100.0f + WidthM * 100.0f, WidthM * 100.0f, 1.0f),
        Color);
    Comp->SetRelativeRotation(FRotator(0.0f, YawDeg, 0.0f));
}

void ALainFunPitchActor::AddGoalFrame(float GoalX_M, float SignX, const lainfun::PhysicsConfig& Cfg)
{
    const float HalfGW = Cfg.goalWidth * 0.5f;
    const float GoalH = Cfg.goalHeight;
    const float GoalD = Cfg.goalDepth;
    const float PostThick = 0.12f;
    const FLinearColor White(0.95f, 0.96f, 0.98f, 1.0f);
    const FLinearColor NetTint(0.75f, 0.80f, 0.86f, 1.0f);
    const FString SideTag = (SignX < 0.0f) ? TEXT("HomeGoal") : TEXT("AwayGoal");

    // Left & right vertical goalposts
    AddBoxPart(SideTag + TEXT("_PostL"),
               FVector(GoalX_M * 100.0f, -HalfGW * 100.0f, GoalH * 50.0f),
               FVector(PostThick * 100.0f, PostThick * 100.0f, GoalH * 100.0f), White);
    AddBoxPart(SideTag + TEXT("_PostR"),
               FVector(GoalX_M * 100.0f, HalfGW * 100.0f, GoalH * 50.0f),
               FVector(PostThick * 100.0f, PostThick * 100.0f, GoalH * 100.0f), White);

    // Crossbar
    AddBoxPart(SideTag + TEXT("_Crossbar"),
               FVector(GoalX_M * 100.0f, 0.0f, GoalH * 100.0f),
               FVector(PostThick * 100.0f, (Cfg.goalWidth + PostThick) * 100.0f, PostThick * 100.0f), White);

    // Back stanchions & top/bottom net support bars
    const float BackX = GoalX_M + SignX * GoalD;
    AddBoxPart(SideTag + TEXT("_BackL"),
               FVector(BackX * 100.0f, -HalfGW * 100.0f, GoalH * 50.0f),
               FVector(8.0f, 8.0f, GoalH * 100.0f), NetTint);
    AddBoxPart(SideTag + TEXT("_BackR"),
               FVector(BackX * 100.0f, HalfGW * 100.0f, GoalH * 50.0f),
               FVector(8.0f, 8.0f, GoalH * 100.0f), NetTint);
    AddBoxPart(SideTag + TEXT("_BackTop"),
               FVector(BackX * 100.0f, 0.0f, GoalH * 100.0f),
               FVector(8.0f, Cfg.goalWidth * 100.0f, 8.0f), NetTint);
    AddBoxPart(SideTag + TEXT("_BackGround"),
               FVector(BackX * 100.0f, 0.0f, 4.0f),
               FVector(8.0f, Cfg.goalWidth * 100.0f, 8.0f), NetTint);

    // Side roof & ground rails
    const float MidDepthX = (GoalX_M + BackX) * 0.5f;
    for (float SideY : {-HalfGW, HalfGW})
    {
        const FString YTag = (SideY < 0.0f) ? TEXT("N") : TEXT("P");
        AddBoxPart(SideTag + TEXT("_SideTop_") + YTag,
                   FVector(MidDepthX * 100.0f, SideY * 100.0f, GoalH * 100.0f),
                   FVector(GoalD * 100.0f, 8.0f, 8.0f), NetTint);
        AddBoxPart(SideTag + TEXT("_SideBot_") + YTag,
                   FVector(MidDepthX * 100.0f, SideY * 100.0f, 4.0f),
                   FVector(GoalD * 100.0f, 8.0f, 8.0f), NetTint);
    }
}

void ALainFunPitchActor::BuildPitch(const lainfun::PhysicsConfig& Cfg)
{
    const float HalfL = Cfg.HalfLength();
    const float HalfW = Cfg.HalfWidth();
    const FLinearColor ApronColor(0.05f, 0.16f, 0.09f, 1.0f);
    const FLinearColor GrassDark(0.07f, 0.30f, 0.13f, 1.0f);
    const FLinearColor GrassLight(0.09f, 0.37f, 0.16f, 1.0f);
    const FLinearColor Chalk(0.95f, 0.97f, 0.95f, 1.0f);

    // Stadium outer apron
    AddBoxPart(TEXT("StadiumApron"),
               FVector(0.0f, 0.0f, -12.0f),
               FVector((Cfg.pitchLength + 24.0f) * 100.0f, (Cfg.pitchWidth + 22.0f) * 100.0f, 20.0f),
               ApronColor);

    // 14 alternating mowed turf stripes (105m x 68m)
    constexpr int NumStripes = 14;
    const float StripeLenM = Cfg.pitchLength / static_cast<float>(NumStripes);
    for (int i = 0; i < NumStripes; ++i)
    {
        const float CenterX_M = -HalfL + (i + 0.5f) * StripeLenM;
        AddBoxPart(FString::Printf(TEXT("TurfStripe_%d"), i),
                   FVector(CenterX_M * 100.0f, 0.0f, -5.0f),
                   FVector(StripeLenM * 100.0f, Cfg.pitchWidth * 100.0f, 10.0f),
                   (i % 2 == 0) ? GrassDark : GrassLight);
    }

    const float LW = 0.14f;  // 14cm FIFA chalk line width

    // Touchlines & Goal lines
    AddLineSegment(TEXT("Touchline_Top"),    {-HalfL, -HalfW}, { HalfL, -HalfW}, LW, Chalk);
    AddLineSegment(TEXT("Touchline_Bottom"), {-HalfL,  HalfW}, { HalfL,  HalfW}, LW, Chalk);
    AddLineSegment(TEXT("Goalline_Left"),    {-HalfL, -HalfW}, {-HalfL,  HalfW}, LW, Chalk);
    AddLineSegment(TEXT("Goalline_Right"),   { HalfL, -HalfW}, { HalfL,  HalfW}, LW, Chalk);
    AddLineSegment(TEXT("HalfwayLine"),      {  0.0f, -HalfW}, {  0.0f,  HalfW}, LW, Chalk);

    // Center circle (28 segmented chords for crisp 9.15m ring)
    constexpr int CircleSegs = 28;
    constexpr float CenterR = 9.15f;
    for (int i = 0; i < CircleSegs; ++i)
    {
        const float A0 = (2.0f * PI * i) / CircleSegs;
        const float A1 = (2.0f * PI * (i + 1)) / CircleSegs;
        AddLineSegment(FString::Printf(TEXT("CenterCircle_%d"), i),
                       {FMath::Cos(A0) * CenterR, FMath::Sin(A0) * CenterR},
                       {FMath::Cos(A1) * CenterR, FMath::Sin(A1) * CenterR},
                       LW, Chalk);
    }
    AddBoxPart(TEXT("CenterSpot"), FVector(0.0f, 0.0f, 1.6f), FVector(34.0f, 34.0f, 1.2f), Chalk);

    // Penalty Areas, Goal Areas & Penalty Spots (both ends)
    const float HalfPAW = Cfg.penaltyAreaWidth * 0.5f;
    const float HalfGAW = Cfg.goalAreaWidth * 0.5f;
    for (int Side = 0; Side < 2; ++Side)
    {
        const float SignX = (Side == 0) ? -1.0f : 1.0f;
        const float GoalX = SignX * HalfL;
        const float PenInnerX = GoalX - SignX * Cfg.penaltyAreaLength;
        const float GoalInnerX = GoalX - SignX * Cfg.goalAreaLength;
        const FString Tag = (Side == 0) ? TEXT("L_") : TEXT("R_");

        AddLineSegment(Tag + TEXT("PA_Top"),   {GoalX, -HalfPAW}, {PenInnerX, -HalfPAW}, LW, Chalk);
        AddLineSegment(Tag + TEXT("PA_Bot"),   {GoalX,  HalfPAW}, {PenInnerX,  HalfPAW}, LW, Chalk);
        AddLineSegment(Tag + TEXT("PA_Front"), {PenInnerX, -HalfPAW}, {PenInnerX, HalfPAW}, LW, Chalk);

        AddLineSegment(Tag + TEXT("GA_Top"),   {GoalX, -HalfGAW}, {GoalInnerX, -HalfGAW}, LW, Chalk);
        AddLineSegment(Tag + TEXT("GA_Bot"),   {GoalX,  HalfGAW}, {GoalInnerX,  HalfGAW}, LW, Chalk);
        AddLineSegment(Tag + TEXT("GA_Front"), {GoalInnerX, -HalfGAW}, {GoalInnerX, HalfGAW}, LW, Chalk);

        const float SpotX = GoalX - SignX * 11.0f;
        AddBoxPart(Tag + TEXT("PenSpot"), FVector(SpotX * 100.0f, 0.0f, 1.6f), FVector(32.0f, 32.0f, 1.2f), Chalk);

        AddGoalFrame(GoalX, SignX, Cfg);
    }
}
