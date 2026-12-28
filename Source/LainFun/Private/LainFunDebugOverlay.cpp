#include "LainFunDebugOverlay.h"

#include "DrawDebugHelpers.h"
#include "Engine/World.h"

void FLainFunDebugOverlay::DrawOverlays(UWorld* World,
                                        const lainfun::MatchSimulation& Sim,
                                        ELainFunOverlayMode Mode)
{
    if (!World || Mode == ELainFunOverlayMode::Off)
    {
        return;
    }

    const lainfun::PhysicsConfig& Cfg = Sim.Config();
    const float HalfW = Cfg.HalfWidth();
    constexpr float ZLine = 12.0f;

    // 1. Live Offside Lines (Home cyan, Away red)
    const float HomeOffX = Sim.HomeTactics().offsideLineX * 100.0f;
    const float AwayOffX = Sim.AwayTactics().offsideLineX * 100.0f;
    DrawDebugLine(World, FVector(HomeOffX, -HalfW * 100.0f, ZLine), FVector(HomeOffX, HalfW * 100.0f, ZLine),
                  FColor(56, 189, 248), false, -1.0f, 0, 5.0f);
    DrawDebugLine(World, FVector(AwayOffX, -HalfW * 100.0f, ZLine), FVector(AwayOffX, HalfW * 100.0f, ZLine),
                  FColor(239, 68, 68), false, -1.0f, 0, 5.0f);

    // 2. PA2 Assist Cone & Locked Target Line
    const lainfun::PA2TargetResult& PA2 = Sim.ActivePA2Overlay();
    if (PA2.valid)
    {
        const FVector Origin = ULainFunSimSubsystem::Sim2DToUnreal(PA2.aimOrigin, 0.16f);
        const FVector Target = ULainFunSimSubsystem::Sim2DToUnreal(PA2.targetPoint, 0.16f);
        const float BaseYaw = FMath::Atan2(PA2.rawAimDir.y, PA2.rawAimDir.x);
        const float HalfRad = FMath::DegreesToRadians(PA2.coneHalfAngleDeg);
        const float ConeLenCm = 1800.0f;

        const FVector LeftEdge = Origin + FVector(FMath::Cos(BaseYaw - HalfRad), FMath::Sin(BaseYaw - HalfRad), 0.0f) * ConeLenCm;
        const FVector RightEdge = Origin + FVector(FMath::Cos(BaseYaw + HalfRad), FMath::Sin(BaseYaw + HalfRad), 0.0f) * ConeLenCm;

        DrawDebugLine(World, Origin, LeftEdge, FColor(34, 197, 94), false, -1.0f, 0, 3.0f);
        DrawDebugLine(World, Origin, RightEdge, FColor(34, 197, 94), false, -1.0f, 0, 3.0f);
        DrawDebugDirectionalArrow(World, Origin, Target, 45.0f, FColor(74, 222, 128), false, -1.0f, 0, 5.0f);
    }

    // 3. Ball Predicted Flight Arc & Landing Ring
    const auto& Arc = Sim.PredictedBallArc();
    if (Arc.size() >= 2)
    {
        for (size_t i = 1; i < Arc.size(); ++i)
        {
            DrawDebugLine(World,
                          ULainFunSimSubsystem::SimToUnreal(Arc[i - 1]),
                          ULainFunSimSubsystem::SimToUnreal(Arc[i]),
                          FColor(250, 204, 21), false, -1.0f, 0, 4.0f);
        }
        const FVector Land = ULainFunSimSubsystem::Sim2DToUnreal(Sim.Ball().predictedLandingPos.XY(), 0.15f);
        DrawDebugCircle(World, Land, 75.0f, 20, FColor(250, 204, 21), false, -1.0f, 0, 5.0f,
                        FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), false);
    }

    // 4. Per-Player Match-Up Cones + (in Full Mode) Formation Anchors & Off-ball Run Arrows
    const auto& Players = Sim.Players();
    const float ConeHalfRad = FMath::DegreesToRadians(Cfg.matchUpConeHalfAngleDeg);
    const float ConeRadiusCm = Cfg.matchUpInterceptRadius * 100.0f;

    for (const auto& P : Players)
    {
        if (!P.IsActiveOnPitch()) continue;
        const FVector PPos = ULainFunSimSubsystem::Sim2DToUnreal(P.pos.XY(), 0.16f);

        if (P.isMatchUp)
        {
            const FVector Left = PPos + FVector(FMath::Cos(P.facingYaw - ConeHalfRad), FMath::Sin(P.facingYaw - ConeHalfRad), 0.0f) * ConeRadiusCm;
            const FVector Right = PPos + FVector(FMath::Cos(P.facingYaw + ConeHalfRad), FMath::Sin(P.facingYaw + ConeHalfRad), 0.0f) * ConeRadiusCm;
            DrawDebugLine(World, PPos, Left, FColor(56, 189, 248), false, -1.0f, 0, 4.5f);
            DrawDebugLine(World, PPos, Right, FColor(56, 189, 248), false, -1.0f, 0, 4.5f);
            DrawDebugLine(World, Left, Right, FColor(56, 189, 248), false, -1.0f, 0, 3.0f);
        }

        if (Mode == ELainFunOverlayMode::Full && !P.IsGoalkeeper())
        {
            const FColor TeamCol = (P.team == lainfun::TeamSide::Home) ? FColor(120, 195, 255) : FColor(255, 145, 145);
            const FVector Anchor = ULainFunSimSubsystem::Sim2DToUnreal(P.formationAnchor, 0.12f);
            const FVector Target = ULainFunSimSubsystem::Sim2DToUnreal(P.aiTargetPos, 0.18f);

            // Ghost anchor dot
            DrawDebugCircle(World, Anchor, 32.0f, 10, TeamCol, false, -1.0f, 0, 2.0f,
                            FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), false);

            // Run / intent arrow if moving significantly
            if (FVector::Dist2D(PPos, Target) > 150.0f)
            {
                DrawDebugDirectionalArrow(World, PPos, Target, 30.0f, TeamCol, false, -1.0f, 0, 2.5f);
            }
        }
    }
}
