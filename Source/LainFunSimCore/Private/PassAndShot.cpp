#include "LainFunSimCore/PassAndShot.h"

#include <cmath>
#include <limits>

namespace lainfun {

PA2TargetResult PassAndShot::SelectPA2Target(const PlayerRuntimeState& passer,
                                             const Vec2& rawAimDir,
                                             float power01,
                                             bool isThroughPass,
                                             bool isLoftedPass,
                                             const std::array<PlayerRuntimeState, 22>& players,
                                             const PhysicsConfig& cfg) {
    PA2TargetResult result;
    result.aimOrigin = passer.pos.XY();
    result.rawAimDir = (rawAimDir.LengthSq() > 0.01f) ? rawAimDir.Normalized() : DirFromYaw(passer.facingYaw);
    result.coneHalfAngleDeg = cfg.pa2AssistConeDeg;

    const float maxConeRad = DegToRad(cfg.pa2AssistConeDeg);
    // Ideal pass distance scales smoothly with power bar
    const float desiredDist = isLoftedPass
        ? LerpVal(14.0f, 44.0f, power01)
        : (isThroughPass ? LerpVal(10.0f, 32.0f, power01) : LerpVal(6.0f, 26.0f, power01));
    const float maxRange = isLoftedPass ? 56.0f : (isThroughPass ? 42.0f : 34.0f);

    float bestScore = -1e9f;
    int bestId = -1;
    Vec2 bestPoint = passer.pos.XY() + result.rawAimDir * desiredDist;

    for (const auto& mate : players) {
        if (!mate.IsActiveOnPitch() || mate.team != passer.team || mate.playerId == passer.playerId) {
            continue;
        }
        // Lead the target ahead of their velocity for through passes
        Vec2 leadPos = mate.pos.XY();
        if (isThroughPass) {
            const Vec2 runLead = mate.vel.XY() * 0.72f + result.rawAimDir * LerpVal(3.0f, 8.5f, power01);
            leadPos += runLead;
            leadPos.x = ClampVal(leadPos.x, -cfg.HalfLength() + 1.5f, cfg.HalfLength() - 1.5f);
            leadPos.y = ClampVal(leadPos.y, -cfg.HalfWidth() + 1.5f, cfg.HalfWidth() - 1.5f);
        } else {
            leadPos += mate.vel.XY() * 0.25f;
        }

        const Vec2 toMate = leadPos - passer.pos.XY();
        const float dist = toMate.Length();
        if (dist < 2.2f || dist > maxRange) continue;

        const Vec2 dirToMate = toMate / dist;
        const float cosAngle = ClampVal(Vec2::Dot(result.rawAimDir, dirToMate), -1.0f, 1.0f);
        const float angle = std::acos(cosAngle);
        if (angle > maxConeRad) continue;

        const float angleScore = 1.0f - (angle / maxConeRad);
        const float distDelta = std::fabs(dist - desiredDist);
        const float distScore = ClampVal(1.0f - distDelta / (maxRange * 0.65f), 0.0f, 1.0f);

        // Passing lane safety: penalize opponents sitting along the pass corridor (lofted passes fly over!)
        float minOppLaneDist = 10.0f;
        if (!isLoftedPass) {
            for (const auto& opp : players) {
                if (!opp.IsActiveOnPitch() || opp.team == passer.team) continue;
                float segT = 0.0f;
                const float d = PointToSegmentDistance2D(opp.pos.XY(), passer.pos.XY(), leadPos, &segT);
                if (segT > 0.08f && segT < 0.95f && d < minOppLaneDist) {
                    minOppLaneDist = d;
                }
            }
        }
        const float safetyScore = ClampVal(minOppLaneDist / 4.2f, 0.0f, 1.0f);

        const float totalScore =
            cfg.pa2DirectionWeight * (0.70f * angleScore + 0.30f * distScore) +
            cfg.pa2SafetyWeight * safetyScore;

        if (totalScore > bestScore) {
            bestScore = totalScore;
            bestId = mate.playerId;
            bestPoint = leadPos;
        }
    }

    if (bestId >= 0) {
        result.targetPlayerId = bestId;
        result.targetPoint = bestPoint;
        result.score = bestScore;
        result.valid = true;
    } else {
        result.targetPlayerId = -1;
        result.targetPoint = passer.pos.XY() + result.rawAimDir * desiredDist;
        result.score = 0.0f;
        result.valid = false;
    }
    return result;
}

bool PassAndShot::IsDynamicVolleyEligible(const PlayerRuntimeState& shooter,
                                          const BallState& ball,
                                          const PhysicsConfig& cfg) {
    if (ball.ownerPlayerId >= 0) return false;
    const float hDist = Vec2::Distance(shooter.pos.XY(), ball.pos.XY());
    return (hDist <= 1.70f) &&
           (ball.pos.z >= cfg.dynamicVolleyMinHeight) &&
           (ball.pos.z <= cfg.dynamicVolleyMaxHeight);
}

KickExecutionEvent PassAndShot::ExecutePass(PlayerRuntimeState& passer,
                                            ActionChargeType passType,
                                            float power01,
                                            bool isStunning,
                                            const Vec2& aimDir,
                                            BallState& ball,
                                            const std::array<PlayerRuntimeState, 22>& players,
                                            const PhysicsConfig& cfg,
                                            DeterministicRng& rng,
                                            PA2TargetResult* outOverlay) {
    KickExecutionEvent ev;
    const float pwr = ClampVal(power01, 0.12f, 1.0f);
    const bool isThrough = (passType == ActionChargeType::ThroughPass);
    const bool isLofted = (passType == ActionChargeType::LoftedPass);

    const PA2TargetResult target = SelectPA2Target(passer, aimDir, pwr, isThrough, isLofted, players, cfg);
    if (outOverlay) *outOverlay = target;

    Vec2 toTarget = target.targetPoint - passer.pos.XY();
    float dist = toTarget.Length();
    Vec2 kickDir = (dist > kEpsilon) ? (toTarget / dist) : DirFromYaw(passer.facingYaw);

    // Slight blend toward raw player aim (PA2 leaves subtle manual expression!)
    if (aimDir.LengthSq() > 0.04f && target.valid) {
        kickDir = (kickDir * 0.86f + aimDir.Normalized() * 0.14f).Normalized();
    }

    // Accuracy spread driven by lowPass/loftedPass attribute, weak foot, posture & fatigue
    const float passAttr = PlayerAttributes::Norm(isLofted ? passer.profile.attrs.loftedPass : passer.profile.attrs.lowPass);
    const float bodyAngle = std::fabs(AngleDiff(passer.facingYaw, YawFromDir(kickDir)));
    const float postureError = (bodyAngle > DegToRad(75.0f)) ? 1.55f : 1.0f;
    const float fatigueError = 1.0f + (1.0f - ClampVal(passer.stamina, 0.0f, 1.0f)) * 0.45f;
    const float maxErrDeg = (4.8f - 3.6f * passAttr) * postureError * fatigueError * (isStunning ? 0.85f : 1.0f);
    const float errRad = DegToRad(rng.NextNormalApprox() * (maxErrDeg * 0.45f));
    const float finalYaw = WrapAngle(YawFromDir(kickDir) + errRad);
    kickDir = DirFromYaw(finalYaw);

    float horizSpeed = 14.0f;
    float vertSpeed = 0.0f;
    float sideSpin = 0.0f;
    float topSpin = 0.0f;

    if (isLofted) {
        // Compute ballistic launch speed to land cleanly near target
        const float targetDist = ClampVal(dist, 10.0f, 52.0f);
        vertSpeed = LerpVal(6.8f, 12.6f, pwr) * (isStunning ? 0.84f : 1.0f);  // stunning lofted pass is whipped & flatter!
        const float flightTime = ClampVal(2.0f * vertSpeed / cfg.gravity, 0.9f, 2.5f);
        horizSpeed = ClampVal((targetDist / flightTime) * 1.18f, 13.0f, 29.0f);
        if (isStunning) {
            horizSpeed *= cfg.stunningSpeedMultiplier;
            topSpin = cfg.stunningDipSpin * 0.7f;
            sideSpin = (passer.profile.foot == PreferredFoot::Right) ? -14.0f : 14.0f;
        } else {
            // Classic PES backspin floated diagonal pass
            topSpin = -9.5f;
        }
    } else if (isThrough) {
        const float targetDist = ClampVal(dist, 8.0f, 40.0f);
        horizSpeed = ClampVal(std::sqrt(2.0f * cfg.turfRollingFriction * targetDist) * 1.55f + pwr * 4.5f, 14.5f, 27.5f);
        if (isStunning) {
            horizSpeed *= cfg.stunningSpeedMultiplier;
            topSpin = cfg.stunningDipSpin * 0.4f;
        }
        vertSpeed = isStunning ? 0.35f : 0.12f;
    } else {
        const float targetDist = ClampVal(dist, 5.0f, 34.0f);
        horizSpeed = ClampVal(std::sqrt(2.0f * cfg.turfRollingFriction * targetDist) * 1.52f + pwr * 3.8f, 13.5f, 26.0f);
        if (isStunning) {
            horizSpeed *= cfg.stunningSpeedMultiplier;
            vertSpeed = 0.25f;
            topSpin = cfg.stunningDipSpin * 0.35f;
        }
    }

    // Release ball cleanly
    ball.ownerPlayerId = -1;
    passer.hasBall = false;
    passer.facingYaw = finalYaw;
    passer.kickLegSwing = 1.0f;
    passer.kickFootIsRight = (passer.profile.foot == PreferredFoot::Right);
    passer.dribbleTouchCooldown = 0.26f;
    passer.kickLockTimer = isStunning ? 0.22f : 0.12f;

    ball.pos = Vec3{passer.pos.XY() + kickDir * 0.62f, std::max(ball.pos.z, cfg.ballRadius + 0.02f)};
    ball.vel = Vec3{kickDir * horizSpeed, vertSpeed};
    ball.spin = BallPhysics::MakeKickSpin(kickDir, sideSpin, topSpin);
    ball.lastTouchPlayerId = passer.playerId;
    ball.lastTouchTeam = passer.team;
    ball.intendedReceiverId = target.targetPlayerId;
    ball.kickOrigin = ball.pos;
    ball.isShotInFlight = false;
    ball.timeSinceKick = 0.0f;
    ball.hitWoodwork = false;
    ++ball.kickSequenceId;

    if (isStunning) {
        ball.lastKickKind = BallKickKind::StunningPass;
    } else if (isLofted) {
        ball.lastKickKind = BallKickKind::LoftedPass;
    } else if (isThrough) {
        ball.lastKickKind = BallKickKind::ThroughPass;
    } else {
        ball.lastKickKind = BallKickKind::GroundPass;
    }

    BallPhysics::PredictTrajectory(ball, cfg, 3.0f, ball.predictedLandingPos, ball.predictedFlightTime);

    ev.kicked = true;
    ev.kind = ball.lastKickKind;
    ev.kickerPlayerId = passer.playerId;
    ev.intendedTargetId = target.targetPlayerId;
    ev.wasStunning = isStunning;
    return ev;
}

KickExecutionEvent PassAndShot::ExecuteShot(PlayerRuntimeState& shooter,
                                            float power01,
                                            bool isStunning,
                                            bool isFinesse,
                                            bool forceDynamicVolley,
                                            const Vec2& aimDir,
                                            float attackDirX,
                                            BallState& ball,
                                            const PhysicsConfig& cfg,
                                            DeterministicRng& rng) {
    KickExecutionEvent ev;
    const float pwr = ClampVal(power01, 0.15f, 1.0f);
    const bool isVolley = forceDynamicVolley || IsDynamicVolleyEligible(shooter, ball, cfg);

    // Goal mouth target in attacking direction
    const float goalX = attackDirX * cfg.HalfLength();
    const float halfGoalW = cfg.goalWidth * 0.5f - 0.35f;

    // Interpret player's vertical aim component (aimDir.y) to pick near/far corner inside the frame
    float targetY = 0.0f;
    if (aimDir.LengthSq() > 0.04f) {
        const Vec2 nAim = aimDir.Normalized();
        targetY = ClampVal(nAim.y * (halfGoalW * 1.18f), -halfGoalW * 1.05f, halfGoalW * 1.05f);
    } else {
        // Default smart corner opposite to shooter Y offset
        targetY = (shooter.pos.y >= 0.0f) ? -halfGoalW * 0.72f : halfGoalW * 0.72f;
    }

    const Vec2 toGoalPoint = Vec2{goalX, targetY} - shooter.pos.XY();
    const float distToGoal = std::max(toGoalPoint.Length(), 2.0f);
    Vec2 shotDir = toGoalPoint / distToGoal;

    // Shot attributes & realistic composure/posture dispersion
    const float finNorm = PlayerAttributes::Norm(shooter.profile.attrs.finishing);
    const float curlNorm = PlayerAttributes::Norm(shooter.profile.attrs.curl);
    const float balNorm = PlayerAttributes::Norm(shooter.profile.attrs.balance);

    const float bodyAngle = std::fabs(AngleDiff(shooter.facingYaw, YawFromDir(shotDir)));
    const float postureMult = (bodyAngle > DegToRad(65.0f)) ? 1.45f : 1.0f;
    const float fatigueMult = 1.0f + (1.0f - ClampVal(shooter.stamina, 0.0f, 1.0f)) * 0.40f;
    const float overchargePenalty = (pwr > 0.88f) ? (1.0f + (pwr - 0.88f) * 4.5f) : 1.0f;
    const float spreadDeg = (5.4f - 3.6f * finNorm) * postureMult * fatigueMult * overchargePenalty *
                            (isFinesse ? 0.78f : 1.0f) * (isVolley ? (1.18f - 0.28f * balNorm) : 1.0f);

    const float yawErr = DegToRad(rng.NextNormalApprox() * (spreadDeg * 0.38f));
    float finalYaw = WrapAngle(YawFromDir(shotDir) + yawErr);

    // Base horizontal shot speed (m/s)
    float horizSpeed = LerpVal(19.5f, 31.5f, pwr) * (0.90f + 0.16f * finNorm);
    float targetHeight = LerpVal(0.32f, cfg.goalHeight * 0.92f, pwr);
    if (pwr > 0.90f) {
        // Over-charged blast risks sailing over the crossbar!
        targetHeight += (pwr - 0.90f) * 11.0f;
    }

    float sideSpin = 0.0f;
    float topSpin = 5.0f;

    if (isVolley) {
        horizSpeed *= cfg.dynamicVolleyPowerBonus;
        topSpin = 18.0f + 10.0f * finNorm;  // Crisp downward volley snap!
        targetHeight = ClampVal(targetHeight * 0.82f, 0.35f, cfg.goalHeight * 0.85f);
    } else if (isStunning) {
        horizSpeed *= cfg.stunningSpeedMultiplier;
        topSpin = cfg.stunningDipSpin;       // Iconic PES dipping stunning strike!
        targetHeight = ClampVal(targetHeight + 0.35f, 0.50f, cfg.goalHeight * 1.08f);
    } else if (isFinesse) {
        horizSpeed *= 0.87f;                 // Controlled placed curler
        // Curl bends inward toward the far corner around the goalkeeper!
        const float bendSign = (targetY >= shooter.pos.y) ? 1.0f : -1.0f;
        const float curlStrength = cfg.finesseShotSideSpin * (0.70f + 0.45f * curlNorm);
        sideSpin = bendSign * curlStrength;
        // Compensate initial launch angle slightly outward so Magnus curve bends back inside the post!
        finalYaw = WrapAngle(finalYaw - bendSign * DegToRad(LerpVal(4.5f, 10.5f, ClampVal(distToGoal / 26.0f, 0.0f, 1.0f))));
        topSpin = 10.0f;
    }

    shotDir = DirFromYaw(finalYaw);

    // Ballistic vertical launch speed accounting for gravity + topspin dip
    const float estTime = ClampVal(distToGoal / std::max(horizSpeed, 8.0f), 0.12f, 1.45f);
    const float effectiveG = cfg.gravity + topSpin * cfg.magnusCoeff * horizSpeed * 0.55f;
    const float startZ = std::max(ball.pos.z, cfg.ballRadius + 0.03f);
    float vertSpeed = (targetHeight - startZ + 0.5f * effectiveG * estTime * estTime) / estTime;
    vertSpeed = ClampVal(vertSpeed, -2.5f, 15.5f);

    ball.ownerPlayerId = -1;
    shooter.hasBall = false;
    shooter.facingYaw = finalYaw;
    shooter.kickLegSwing = 1.0f;
    shooter.kickFootIsRight = (shooter.profile.foot == PreferredFoot::Right);
    shooter.dribbleTouchCooldown = 0.32f;
    shooter.kickLockTimer = isStunning ? 0.26f : 0.16f;

    ball.pos = Vec3{shooter.pos.XY() + shotDir * 0.65f, startZ};
    ball.vel = Vec3{shotDir * horizSpeed, vertSpeed};
    ball.spin = BallPhysics::MakeKickSpin(shotDir, sideSpin, topSpin);
    ball.lastTouchPlayerId = shooter.playerId;
    ball.lastTouchTeam = shooter.team;
    ball.intendedReceiverId = -1;
    ball.kickOrigin = ball.pos;
    ball.isShotInFlight = true;
    ball.timeSinceKick = 0.0f;
    ball.hitWoodwork = false;
    ++ball.kickSequenceId;

    if (isVolley) {
        ball.lastKickKind = BallKickKind::DynamicVolley;
    } else if (isStunning) {
        ball.lastKickKind = BallKickKind::StunningShot;
    } else if (isFinesse) {
        ball.lastKickKind = BallKickKind::FinesseShot;
    } else {
        ball.lastKickKind = BallKickKind::NormalShot;
    }

    BallPhysics::PredictTrajectory(ball, cfg, 2.5f, ball.predictedLandingPos, ball.predictedFlightTime);

    ev.kicked = true;
    ev.kind = ball.lastKickKind;
    ev.kickerPlayerId = shooter.playerId;
    ev.wasStunning = isStunning;
    ev.wasFinesse = isFinesse;
    ev.wasDynamicVolley = isVolley;
    return ev;
}

KickExecutionEvent PassAndShot::ExecuteClearance(PlayerRuntimeState& clearer,
                                                 float attackDirX,
                                                 BallState& ball,
                                                 const PhysicsConfig& cfg,
                                                 DeterministicRng& rng) {
    KickExecutionEvent ev;
    const Vec2 dir = Vec2{attackDirX, rng.NextRange(-0.45f, 0.45f)}.Normalized();
    ball.ownerPlayerId = -1;
    clearer.hasBall = false;
    clearer.facingYaw = YawFromDir(dir);
    clearer.kickLegSwing = 1.0f;
    clearer.dribbleTouchCooldown = 0.30f;
    clearer.kickLockTimer = 0.16f;

    ball.pos = Vec3{clearer.pos.XY() + dir * 0.62f, std::max(ball.pos.z, cfg.ballRadius + 0.05f)};
    ball.vel = Vec3{dir * 25.5f, 11.2f};
    ball.spin = BallPhysics::MakeKickSpin(dir, 0.0f, -6.0f);
    ball.lastTouchPlayerId = clearer.playerId;
    ball.lastTouchTeam = clearer.team;
    ball.kickOrigin = ball.pos;
    ball.isShotInFlight = false;
    ball.timeSinceKick = 0.0f;
    ++ball.kickSequenceId;
    ball.lastKickKind = BallKickKind::Clearance;
    BallPhysics::PredictTrajectory(ball, cfg, 3.0f, ball.predictedLandingPos, ball.predictedFlightTime);

    ev.kicked = true;
    ev.kind = BallKickKind::Clearance;
    ev.kickerPlayerId = clearer.playerId;
    return ev;
}

KickExecutionEvent PassAndShot::UpdatePlayerKickControls(PlayerRuntimeState& player,
                                                         const PlayerInputFrame& input,
                                                         BallState& ball,
                                                         const std::array<PlayerRuntimeState, 22>& players,
                                                         const PhysicsConfig& cfg,
                                                         float attackDirX,
                                                         DeterministicRng& rng,
                                                         float dt,
                                                         PA2TargetResult* outOverlay) {
    KickExecutionEvent ev;

    // Super Cancel immediately aborts any buffered kick charge!
    if (input.superCancelHeld) {
        player.chargeType = ActionChargeType::None;
        player.chargeTime = 0.0f;
        player.chargePower = 0.0f;
        player.chargeIsStunning = false;
        player.chargeIsFinesse = false;
        return ev;
    }

    const bool ownsBall = (player.hasBall && ball.ownerPlayerId == player.playerId);
    const bool volleyReady = IsDynamicVolleyEligible(player, ball, cfg);

    // Live PA2 preview overlay while owning the ball
    const Vec2 aimDir = input.HasMoveInput() ? input.MoveVec() : DirFromYaw(player.facingYaw);
    if (ownsBall && outOverlay) {
        const float previewPower = (player.chargeType != ActionChargeType::None) ? std::max(player.chargePower, 0.25f) : 0.45f;
        const bool isThr = (player.chargeType == ActionChargeType::ThroughPass);
        const bool isLof = (player.chargeType == ActionChargeType::LoftedPass);
        *outOverlay = SelectPA2Target(player, aimDir, previewPower, isThr, isLof, players, cfg);
    }

    // Immediate Dynamic Volley strike when ball is airborne in window & Shoot pressed/released
    if (!ownsBall && volleyReady && (input.shootHeld || input.shootReleased) && player.dribbleTouchCooldown <= 0.0f) {
        const float volleyPower = ClampVal(0.55f + player.chargePower * 0.45f, 0.55f, 0.92f);
        ev = ExecuteShot(player, volleyPower, input.sprintValue > 0.45f, input.finesseHeld, true, aimDir, attackDirX, ball, cfg, rng);
        player.chargeType = ActionChargeType::None;
        player.chargeTime = 0.0f;
        player.chargePower = 0.0f;
        return ev;
    }

    if (!ownsBall) {
        // Drop stale charge if possession was lost
        if (player.chargeType != ActionChargeType::None && !volleyReady) {
            player.chargeType = ActionChargeType::None;
            player.chargeTime = 0.0f;
            player.chargePower = 0.0f;
        }
        return ev;
    }

    // Start charging on hold if idle
    if (player.chargeType == ActionChargeType::None) {
        if (input.shootHeld || input.shootReleased) {
            player.chargeType = ActionChargeType::Shoot;
            player.chargeIsStunning = (input.sprintValue > 0.45f);
            player.chargeIsFinesse = input.finesseHeld && !player.chargeIsStunning;
            player.chargeTime = 0.0f;
            player.chargePower = 0.16f;
            player.chargeAimDir = aimDir;
        } else if (input.passShortHeld || input.passShortReleased) {
            player.chargeType = ActionChargeType::ShortPass;
            player.chargeIsStunning = (input.sprintValue > 0.45f);
            player.chargeIsFinesse = false;
            player.chargeTime = 0.0f;
            player.chargePower = 0.16f;
            player.chargeAimDir = aimDir;
        } else if (input.throughHeld || input.throughReleased) {
            player.chargeType = ActionChargeType::ThroughPass;
            player.chargeIsStunning = (input.sprintValue > 0.45f);
            player.chargeIsFinesse = false;
            player.chargeTime = 0.0f;
            player.chargePower = 0.16f;
            player.chargeAimDir = aimDir;
        } else if (input.loftedHeld || input.loftedReleased) {
            player.chargeType = ActionChargeType::LoftedPass;
            player.chargeIsStunning = (input.sprintValue > 0.45f);
            player.chargeIsFinesse = false;
            player.chargeTime = 0.0f;
            player.chargePower = 0.16f;
            player.chargeAimDir = aimDir;
        }
    }

    if (player.chargeType == ActionChargeType::None) return ev;

    if (input.HasMoveInput()) {
        player.chargeAimDir = aimDir;
    }

    const float fullChargeDur = 0.65f * (player.chargeIsStunning ? cfg.stunningChargeTimeMultiplier : 1.0f);
    player.chargeTime += dt;
    player.chargePower = ClampVal(0.16f + (player.chargeTime / fullChargeDur) * 0.84f, 0.16f, 1.0f);

    bool shouldFire = (player.chargePower >= 1.0f);
    switch (player.chargeType) {
        case ActionChargeType::Shoot:
            if (input.shootReleased || !input.shootHeld) shouldFire = true;
            break;
        case ActionChargeType::ShortPass:
            if (input.passShortReleased || !input.passShortHeld) shouldFire = true;
            break;
        case ActionChargeType::ThroughPass:
            if (input.throughReleased || !input.throughHeld) shouldFire = true;
            break;
        case ActionChargeType::LoftedPass:
            if (input.loftedReleased || !input.loftedHeld) shouldFire = true;
            break;
        default:
            break;
    }

    if (shouldFire) {
        if (player.chargeType == ActionChargeType::Shoot) {
            ev = ExecuteShot(player, player.chargePower, player.chargeIsStunning, player.chargeIsFinesse, false,
                             player.chargeAimDir, attackDirX, ball, cfg, rng);
        } else {
            ev = ExecutePass(player, player.chargeType, player.chargePower, player.chargeIsStunning,
                             player.chargeAimDir, ball, players, cfg, rng, outOverlay);
        }
        player.chargeType = ActionChargeType::None;
        player.chargeTime = 0.0f;
        player.chargePower = 0.0f;
        player.chargeIsStunning = false;
        player.chargeIsFinesse = false;
    }

    return ev;
}

}  // namespace lainfun
