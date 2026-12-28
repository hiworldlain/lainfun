#include "LainFunSimCore/GoalkeeperAI.h"

#include <cmath>

namespace lainfun {

bool GoalkeeperAI::IsSightlineOccluded(const PlayerRuntimeState& gk,
                                       const Vec2& shotOrigin,
                                       const std::array<PlayerRuntimeState, 22>& players) {
    const float totalDist = Vec2::Distance(shotOrigin, gk.pos.XY());
    if (totalDist < 3.5f) return false;

    for (const auto& p : players) {
        if (!p.IsActiveOnPitch() || p.playerId == gk.playerId) continue;
        float t = 0.0f;
        const float d = PointToSegmentDistance2D(p.pos.XY(), shotOrigin, gk.pos.XY(), &t);
        if (t > 0.14f && t < 0.88f && d < 0.82f) {
            return true;
        }
    }
    return false;
}

float GoalkeeperAI::ComputeReactionDelay(const PlayerRuntimeState& gk,
                                         bool occluded,
                                         const PhysicsConfig& cfg) {
    const float reflexNorm = PlayerAttributes::Norm(gk.profile.attrs.gkReflex);
    float delay = cfg.gkBaseReactionDelaySec * (1.28f - 0.50f * reflexNorm);
    if (occluded) {
        delay += cfg.gkOcclusionExtraDelaySec;
    }
    return ClampVal(delay, 0.11f, 0.42f);
}

namespace {

bool PredictGoalLineCrossing(const BallState& ball, float ownGoalX, const PhysicsConfig& cfg,
                             Vec3& outCrossPoint, float& outTimeToLine) {
    const float movingTowardGoal = (ownGoalX < 0.0f) ? -ball.vel.x : ball.vel.x;
    if (movingTowardGoal < 2.5f) return false;

    BallState sim = ball;
    sim.ownerPlayerId = -1;
    const float stepDt = 1.0f / 60.0f;
    float elapsed = 0.0f;
    const float maxT = 2.2f;

    while (elapsed < maxT) {
        const Vec3 prev = sim.pos;
        BallPhysics::StepSubstep(sim, cfg, stepDt);
        elapsed += stepDt;

        const bool crossed = (ownGoalX < 0.0f) ? (sim.pos.x <= ownGoalX + 0.35f) : (sim.pos.x >= ownGoalX - 0.35f);
        if (crossed) {
            outCrossPoint = Vec3{ownGoalX + (ownGoalX < 0.0f ? 0.65f : -0.65f), sim.pos.y, sim.pos.z};
            outTimeToLine = elapsed;
            return (std::fabs(sim.pos.y) <= cfg.goalWidth * 0.5f + 1.8f) && (sim.pos.z <= cfg.goalHeight + 1.2f);
        }
        // Bail if ball reversed away from goal
        if ((ownGoalX < 0.0f && sim.pos.x > prev.x + 0.05f) ||
            (ownGoalX > 0.0f && sim.pos.x < prev.x - 0.05f)) {
            return false;
        }
    }
    return false;
}

}  // namespace

GkSaveEvent GoalkeeperAI::StepGoalkeeper(PlayerRuntimeState& gk,
                                         BallState& ball,
                                         const std::array<PlayerRuntimeState, 22>& players,
                                         const PhysicsConfig& cfg,
                                         float ownGoalX,
                                         bool manualRushOut,
                                         DeterministicRng& rng,
                                         float dt) {
    GkSaveEvent ev;
    if (!gk.IsActiveOnPitch()) return ev;

    if (gk.dribbleTouchCooldown > 0.0f) gk.dribbleTouchCooldown = std::max(0.0f, gk.dribbleTouchCooldown - dt);
    if (gk.kickLockTimer > 0.0f) gk.kickLockTimer = std::max(0.0f, gk.kickLockTimer - dt);
    if (gk.kickLegSwing > 0.0f) gk.kickLegSwing = std::max(0.0f, gk.kickLegSwing - dt * 3.8f);

    const float defendDirX = (ownGoalX < 0.0f) ? 1.0f : -1.0f;  // direction out from own goal toward pitch center
    const float reflexNorm = PlayerAttributes::Norm(gk.profile.attrs.gkReflex);

    // If GK currently owns the ball, clear tracking and let TacticalAI / human distribute
    if (gk.hasBall && ball.ownerPlayerId == gk.playerId) {
        gk.gkTrackingShot = false;
        gk.gkDiveTimer = 0.0f;
        gk.gkIsRushing = false;
        gk.facingYaw = (defendDirX > 0.0f) ? 0.0f : kPi;
        const Vec2 fwd = DirFromYaw(gk.facingYaw);
        ball.pos = Vec3{gk.pos.XY() + fwd * 0.50f, cfg.ballRadius};
        ball.vel = gk.vel;
        return ev;
    }

    // 1) Detect a new incoming shot (never anticipates before ball is actually struck!)
    const bool incomingShot = ball.isShotInFlight && ball.ownerPlayerId < 0 &&
                              ((ownGoalX < 0.0f && ball.vel.x < -3.0f) || (ownGoalX > 0.0f && ball.vel.x > 3.0f));

    if (incomingShot && gk.gkTrackedShotId != ball.kickSequenceId) {
        Vec3 crossPt;
        float tLine = 0.0f;
        if (PredictGoalLineCrossing(ball, ownGoalX, cfg, crossPt, tLine)) {
            gk.gkTrackedShotId = ball.kickSequenceId;
            gk.gkTrackingShot = true;
            gk.gkSightOccluded = IsSightlineOccluded(gk, ball.kickOrigin.XY(), players);
            gk.gkReactionTimer = ComputeReactionDelay(gk, gk.gkSightOccluded, cfg);
            gk.gkInterceptPoint = crossPt;
            gk.gkDiveTimer = 0.0f;
            gk.gkIsRushing = false;
        }
    } else if (!incomingShot) {
        gk.gkTrackingShot = false;
        gk.gkSightOccluded = false;
    }

    // 2) Active dive / save interception after reaction delay expires
    if (gk.gkTrackingShot) {
        const float shotDist = Vec2::Distance(ball.kickOrigin.XY(), Vec2{ownGoalX, 0.0f});
        const bool isCloseRange = (shotDist <= cfg.gkCloseRangeDistance);

        if (gk.gkReactionTimer > 0.0f) {
            gk.gkReactionTimer = std::max(0.0f, gk.gkReactionTimer - dt);
            // Realistic hesitation during visual reaction latency (no pre-kick teleportation!)
            gk.vel *= std::exp(-6.0f * dt);
            gk.pos += gk.vel * dt;
        } else {
            // Re-evaluate live crossing point in case Magnus curl bent the shot!
            Vec3 liveCross;
            float liveT = 0.0f;
            if (PredictGoalLineCrossing(ball, ownGoalX, cfg, liveCross, liveT)) {
                gk.gkInterceptPoint = liveCross;
            }

            Vec2 toIntercept = gk.gkInterceptPoint.XY() - gk.pos.XY();
            const float dist = toIntercept.Length();
            float diveSpeed = cfg.gkMaxDiveSpeed * (0.86f + 0.24f * reflexNorm);
            if (isCloseRange) {
                // eFootball 2027 v6.2 adjustment: reduce unnatural close-range 1v1 super-saves
                diveSpeed *= (1.0f - cfg.gkCloseRangeAnticipationDamp * 0.55f);
            }

            if (dist > 0.12f) {
                const Vec2 dir = toIntercept / dist;
                const float desiredSpeed = std::min(diveSpeed, dist / std::max(dt, 0.016f));
                const float accelRate = isCloseRange ? 22.0f : 34.0f;
                const Vec2 dv = dir * desiredSpeed - gk.vel.XY();
                const float dvLen = dv.Length();
                const float maxDv = accelRate * dt;
                if (dvLen <= maxDv) {
                    gk.vel.x = dir.x * desiredSpeed;
                    gk.vel.y = dir.y * desiredSpeed;
                } else if (dvLen > kEpsilon) {
                    gk.vel.x += (dv.x / dvLen) * maxDv;
                    gk.vel.y += (dv.y / dvLen) * maxDv;
                }
                gk.leanRoll = ClampVal(dir.y * 0.55f, -0.65f, 0.65f);
            } else {
                gk.vel *= 0.85f;
            }
            gk.pos += gk.vel * dt;
            gk.gkDiveTimer += dt;
        }

        // Check physical save reach against the live ball!
        const float horizDist = Vec2::Distance(gk.pos.XY(), ball.pos.XY());
        const float maxHorizReach = isCloseRange ? (0.84f + 0.18f * reflexNorm) : (1.05f + 0.24f * reflexNorm);
        const float maxVertReach = 2.18f + 0.24f * reflexNorm;

        // Only save if reaction delay has mostly elapsed (cannot magically save 0.05s point-blank cannons)
        if (gk.gkReactionTimer <= 0.03f && horizDist <= maxHorizReach && ball.pos.z <= maxVertReach &&
            gk.dribbleTouchCooldown <= 0.0f) {
            const float ballSpeed = ball.vel.Length();
            const float reachEdgeRatio = horizDist / maxHorizReach;

            // Corner precision & high pace can still beat outstretched fingertips
            const float beatFingertipChance = ClampVal((reachEdgeRatio - 0.58f) * 1.15f + (ballSpeed - 24.0f) * 0.025f, 0.0f, 0.65f);
            if (rng.NextUnit() >= beatFingertipChance) {
                ev.saved = true;
                ev.gkPlayerId = gk.playerId;
                gk.gkTrackingShot = false;
                gk.dribbleTouchCooldown = 0.28f;
                ball.lastTouchPlayerId = gk.playerId;
                ball.lastTouchTeam = gk.team;
                ball.isShotInFlight = false;
                ball.timeSinceKick = 0.0f;
                ++ball.kickSequenceId;

                // Clean catch vs realistic parry rebound (second-ball tap-in chance!)
                const bool canCatch = (ballSpeed <= cfg.gkCatchSpeedThreshold) && (reachEdgeRatio < 0.62f) && (ball.pos.z < 1.85f);
                if (canCatch) {
                    ev.caughtCleanly = true;
                    ball.ownerPlayerId = gk.playerId;
                    gk.hasBall = true;
                    ball.pos = Vec3{gk.pos.XY() + Vec2{defendDirX * 0.45f, 0.0f}, cfg.ballRadius};
                    ball.vel = {0.0f, 0.0f, 0.0f};
                    ball.spin = {0.0f, 0.0f, 0.0f};
                } else {
                    ev.parriedRebound = true;
                    // Parry away laterally and out from goal mouth
                    const float sideSign = (ball.pos.y >= gk.pos.y) ? 1.0f : -1.0f;
                    const Vec2 parryDir = Vec2{defendDirX * 0.72f, sideSign * 0.69f + rng.NextRange(-0.18f, 0.18f)}.Normalized();
                    const float reboundSpeed = ClampVal(ballSpeed * cfg.gkReboundPowerFactor, 5.5f, 13.5f);
                    ball.ownerPlayerId = -1;
                    ball.pos = Vec3{gk.pos.XY() + parryDir * 0.75f, ClampVal(ball.pos.z, 0.25f, 1.8f)};
                    ball.vel = Vec3{parryDir * reboundSpeed, rng.NextRange(1.2f, 3.8f)};
                    ball.spin = BallPhysics::MakeKickSpin(parryDir, sideSign * 8.0f, -4.0f);
                    ball.lastKickKind = BallKickKind::GkSaveDeflection;
                    BallPhysics::PredictTrajectory(ball, cfg, 2.0f, ball.predictedLandingPos, ball.predictedFlightTime);
                }
                return ev;
            }
        }

        gk.facingYaw = YawFromDir(ball.pos.XY() - gk.pos.XY());
        return ev;
    }

    // 3) Standard positioning OR Manual GK Rush Out (I / Triangle held off-ball!)
    const bool ballInOwnBox = (std::fabs(ball.pos.x - ownGoalX) <= cfg.penaltyAreaLength + 2.0f) &&
                              (std::fabs(ball.pos.y) <= cfg.penaltyAreaWidth * 0.5f);
    const bool looseClaimable = (ball.ownerPlayerId < 0) && ballInOwnBox && (ball.vel.XY().Length() < 11.0f) &&
                                (Vec2::Distance(gk.pos.XY(), ball.pos.XY()) < 9.5f);

    gk.gkIsRushing = manualRushOut || looseClaimable;
    Vec2 targetPos;
    float moveSpeed = 5.4f;

    if (gk.gkIsRushing) {
        targetPos = ball.pos.XY() + ball.vel.XY() * 0.18f;
        // Clamp GK rush inside reasonable sweeper radius unless manually ordered further
        const float maxAdvance = manualRushOut ? 24.0f : 15.5f;
        const float minX = (ownGoalX < 0.0f) ? ownGoalX + 0.6f : ownGoalX - maxAdvance;
        const float maxX = (ownGoalX < 0.0f) ? ownGoalX + maxAdvance : ownGoalX - 0.6f;
        targetPos.x = ClampVal(targetPos.x, minX, maxX);
        targetPos.y = ClampVal(targetPos.y, -cfg.penaltyAreaWidth * 0.48f, cfg.penaltyAreaWidth * 0.48f);
        moveSpeed = cfg.gkRushSpeed;
    } else {
        // Angle-bisector positioning between goal center and ball
        const Vec2 goalCenter{ownGoalX, 0.0f};
        const Vec2 toBall = ball.pos.XY() - goalCenter;
        const float distToBall = toBall.Length();
        const float advanceDist = ClampVal(distToBall * 0.14f, 1.4f, 7.2f);
        const Vec2 dir = (distToBall > kEpsilon) ? (toBall / distToBall) : Vec2{defendDirX, 0.0f};
        targetPos = goalCenter + dir * advanceDist;
        targetPos.y = ClampVal(targetPos.y, -cfg.goalWidth * 0.45f, cfg.goalWidth * 0.45f);
        if (ownGoalX < 0.0f) {
            targetPos.x = ClampVal(targetPos.x, ownGoalX + 1.0f, ownGoalX + 8.5f);
        } else {
            targetPos.x = ClampVal(targetPos.x, ownGoalX - 8.5f, ownGoalX - 1.0f);
        }
        moveSpeed = 5.8f;
    }

    const Vec2 toTarget = targetPos - gk.pos.XY();
    const float distTarget = toTarget.Length();
    if (distTarget > 0.15f) {
        const Vec2 desiredVel = (toTarget / distTarget) * std::min(moveSpeed, distTarget * 5.0f);
        gk.vel.x = LerpVal(gk.vel.x, desiredVel.x, ClampVal(dt * 9.0f, 0.0f, 1.0f));
        gk.vel.y = LerpVal(gk.vel.y, desiredVel.y, ClampVal(dt * 9.0f, 0.0f, 1.0f));
    } else {
        gk.vel *= std::exp(-10.0f * dt);
    }
    gk.pos += gk.vel * dt;
    gk.pos.z = 0.0f;
    gk.leanRoll = LerpVal(gk.leanRoll, 0.0f, ClampVal(dt * 8.0f, 0.0f, 1.0f));
    gk.leanPitch = LerpVal(gk.leanPitch, 0.06f, ClampVal(dt * 8.0f, 0.0f, 1.0f));
    gk.facingYaw = YawFromDir(ball.pos.XY() - gk.pos.XY());

    // Claim loose ball or smother 1v1 dribbler when rushing close
    const float distBall = Vec2::Distance(gk.pos.XY(), ball.pos.XY());
    if (gk.dribbleTouchCooldown <= 0.0f && distBall < 1.05f && ball.pos.z < 1.9f) {
        if (ball.ownerPlayerId < 0) {
            ball.ownerPlayerId = gk.playerId;
            gk.hasBall = true;
            ball.pos = Vec3{gk.pos.XY() + Vec2{defendDirX * 0.45f, 0.0f}, cfg.ballRadius};
            ball.vel = {0.0f, 0.0f, 0.0f};
            ball.spin = {0.0f, 0.0f, 0.0f};
            ball.lastTouchPlayerId = gk.playerId;
            ball.lastTouchTeam = gk.team;
            ev.saved = true;
            ev.caughtCleanly = true;
            ev.gkPlayerId = gk.playerId;
        } else if (gk.gkIsRushing && players[ball.ownerPlayerId].team != gk.team && distBall < 0.92f) {
            // 1v1 rush smother duel
            if (rng.NextUnit() < (0.42f + 0.25f * reflexNorm)) {
                ball.ownerPlayerId = gk.playerId;
                gk.hasBall = true;
                ball.lastTouchPlayerId = gk.playerId;
                ball.lastTouchTeam = gk.team;
                ev.saved = true;
                ev.caughtCleanly = true;
                ev.gkPlayerId = gk.playerId;
            } else {
                gk.dribbleTouchCooldown = 0.45f;
            }
        }
    }

    return ev;
}

}  // namespace lainfun
