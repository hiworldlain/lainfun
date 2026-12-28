#include "LainFunSimCore/PlayerKinematics.h"

#include <cmath>

namespace lainfun {

float PlayerKinematics::ComputeMaxSprintSpeed(const PlayerRuntimeState& p, const PhysicsConfig& cfg) {
    const float speedNorm = PlayerAttributes::Norm(p.profile.attrs.speed);
    // Range roughly 7.6 m/s (slow GK/CB) to 10.1 m/s (97-pace striker)
    const float rawSprint = cfg.baseMaxSprintSpeed * (0.81f + 0.26f * speedNorm);
    // Low stamina degrades top sprint speed noticeably in late game
    const float fatigueFactor = 0.80f + 0.20f * ClampVal(p.stamina, 0.0f, 1.0f);
    return rawSprint * fatigueFactor;
}

float PlayerKinematics::ComputeTurnRateRad(const PlayerRuntimeState& p, float currentSpeed, const PhysicsConfig& cfg) {
    const float maxSpd = ComputeMaxSprintSpeed(p, cfg);
    const float speedRatio = ClampVal(currentSpeed / (maxSpd > 0.1f ? maxSpd : 1.0f), 0.0f, 1.0f);
    const float balanceNorm = PlayerAttributes::Norm(p.profile.attrs.balance);
    const float tightNorm = PlayerAttributes::Norm(p.profile.attrs.tightPossession);

    // High speed severely widens turning radius (authentic eFootball inertia!)
    const float speedCurve = speedRatio * speedRatio;
    float degPerSec = LerpVal(cfg.turnRateLowSpeedDeg, cfg.turnRateHighSpeedDeg, speedCurve);

    if (p.isFinesseDribble) {
        degPerSec *= (1.18f + 0.16f * tightNorm);
    } else if (p.hasBall) {
        degPerSec *= (0.86f + 0.18f * (0.5f * balanceNorm + 0.5f * tightNorm));
    } else {
        degPerSec *= (0.94f + 0.14f * balanceNorm);
    }

    if (p.imbalanceTimer > 0.0f) {
        degPerSec *= 0.45f;
    }

    return DegToRad(degPerSec);
}

void PlayerKinematics::StepPlayerMovement(PlayerRuntimeState& p,
                                          const PlayerInputFrame& input,
                                          BallState& ball,
                                          const PhysicsConfig& cfg,
                                          float dt) {
    if (!p.IsActiveOnPitch()) return;

    // Decay timers
    if (p.firstTouchLockTimer > 0.0f) p.firstTouchLockTimer = std::max(0.0f, p.firstTouchLockTimer - dt);
    if (p.dribbleTouchCooldown > 0.0f) p.dribbleTouchCooldown = std::max(0.0f, p.dribbleTouchCooldown - dt);
    if (p.knockOnCooldown > 0.0f) p.knockOnCooldown = std::max(0.0f, p.knockOnCooldown - dt);
    if (p.actionCooldown > 0.0f) p.actionCooldown = std::max(0.0f, p.actionCooldown - dt);
    if (p.kickLockTimer > 0.0f) p.kickLockTimer = std::max(0.0f, p.kickLockTimer - dt);
    if (p.kickLegSwing > 0.0f) p.kickLegSwing = std::max(0.0f, p.kickLegSwing - dt * 3.8f);
    p.lastSprintPressTimer += dt;

    // Handle active slide tackle trajectory
    if (p.slideTackleTimer > 0.0f) {
        p.slideTackleTimer = std::max(0.0f, p.slideTackleTimer - dt);
        const float progress = 1.0f - (p.slideTackleTimer / cfg.slideTackleDurationSec);
        const float slideSpeed = cfg.slideTackleSpeed * (1.0f - 0.65f * progress);
        p.vel = Vec3{p.slideDir * slideSpeed, 0.0f};
        p.pos += p.vel * dt;
        p.facingYaw = YawFromDir(p.slideDir);
        p.leanPitch = 0.72f;
        p.leanRoll = 0.0f;
        return;
    }

    // Handle physical contest imbalance stagger
    if (p.imbalanceTimer > 0.0f) {
        p.imbalanceTimer = std::max(0.0f, p.imbalanceTimer - dt);
        p.vel.x = LerpVal(p.vel.x, p.imbalanceVel.x, ClampVal(dt * 8.0f, 0.0f, 1.0f));
        p.vel.y = LerpVal(p.vel.y, p.imbalanceVel.y, ClampVal(dt * 8.0f, 0.0f, 1.0f));
        p.imbalanceVel *= std::exp(-3.5f * dt);
    }

    // Detect sprint double-tap for keyboard knock-on push
    const bool sprintHeld = input.sprintValue > 0.45f;
    bool triggerKnockOn = input.sprintDoubleTap;
    if (sprintHeld && !p.prevSprintHeld) {
        if (p.lastSprintPressTimer <= 0.28f) {
            triggerKnockOn = true;
        }
        p.lastSprintPressTimer = 0.0f;
    }
    p.prevSprintHeld = sprintHeld;

    p.superCancelActive = input.superCancelHeld;
    p.isShielding = p.hasBall && input.matchUpShieldHeld && !p.superCancelActive;
    p.isMatchUp = !p.hasBall && input.matchUpShieldHeld && !p.superCancelActive;
    p.isFinesseDribble = p.hasBall && input.finesseHeld && !sprintHeld && !p.superCancelActive;
    p.isSprinting = sprintHeld && !p.isFinesseDribble && !p.isShielding && !p.isMatchUp;

    const Vec2 rawMove = input.MoveVec();
    const float moveMag = rawMove.Length();
    const float currentSpeed = p.vel.XY().Length();
    const float maxSprint = ComputeMaxSprintSpeed(p, cfg);

    // Smooth steering direction for digital PC keyboard (eliminates jerky 45-deg snaps!)
    if (moveMag > 0.05f) {
        const float rawYaw = YawFromDir(rawMove);
        if (input.isDigitalInput) {
            const float smoothDelta = cfg.keyboardSteerSmoothRate * dt;
            p.desiredSteerYaw = MoveAngleTowards(p.desiredSteerYaw, rawYaw, smoothDelta);
        } else {
            p.desiredSteerYaw = rawYaw;
        }
    } else {
        p.desiredSteerYaw = p.facingYaw;
    }

    // Target speed computation (3-gear keyboard OR continuous analog gamepad trigger)
    float targetSpeed = 0.0f;
    if (moveMag > 0.05f && p.firstTouchLockTimer <= 0.0f && p.kickLockTimer <= 0.0f) {
        if (p.isShielding) {
            targetSpeed = maxSprint * 0.42f * moveMag;
        } else if (p.isMatchUp) {
            targetSpeed = maxSprint * cfg.matchUpJockeySpeedRatio * moveMag;
        } else if (p.isFinesseDribble) {
            targetSpeed = maxSprint * cfg.finesseDribbleSpeedRatio * moveMag;
        } else if (p.hasBall) {
            const float dribbleBase = maxSprint * cfg.baseDribbleSpeedRatio;
            const float dribbleSprint = maxSprint * 0.91f;
            const float throttle = input.isDigitalInput ? (sprintHeld ? 1.0f : 0.0f) : ClampVal(input.sprintValue, 0.0f, 1.0f);
            targetSpeed = LerpVal(dribbleBase, dribbleSprint, throttle) * moveMag;
        } else {
            const float jogBase = maxSprint * 0.72f;
            const float throttle = input.isDigitalInput ? (sprintHeld ? 1.0f : 0.0f) : ClampVal(input.sprintValue, 0.0f, 1.0f);
            targetSpeed = LerpVal(jogBase, maxSprint, throttle) * moveMag;
        }
    }

    // Rotate facing yaw respecting velocity-coupled turning inertia
    const float prevYaw = p.facingYaw;
    const float maxTurnRad = ComputeTurnRateRad(p, currentSpeed, cfg) * dt;
    if (p.isMatchUp) {
        // Match-up jockey faces the ball while strafing!
        const Vec2 toBall = (ball.pos.XY() - p.pos.XY());
        if (toBall.LengthSq() > 0.04f) {
            p.facingYaw = MoveAngleTowards(p.facingYaw, YawFromDir(toBall), maxTurnRad * 1.45f);
        }
    } else if (moveMag > 0.05f) {
        p.facingYaw = MoveAngleTowards(p.facingYaw, p.desiredSteerYaw, maxTurnRad);
    }

    // Compute desired velocity vector
    Vec2 moveDir = p.isMatchUp ? DirFromYaw(p.desiredSteerYaw) : DirFromYaw(p.facingYaw);

    // Turning sharpness causes realistic deceleration / momentum drag (cannot U-turn at 9 m/s!)
    const float yawMismatch = std::fabs(AngleDiff(p.facingYaw, p.desiredSteerYaw));
    if (!p.isMatchUp && moveMag > 0.05f && yawMismatch > DegToRad(25.0f)) {
        const float brakeFactor = ClampVal(1.0f - (yawMismatch / kPi) * 0.68f, 0.28f, 1.0f);
        targetSpeed *= brakeFactor;
    }

    const Vec2 desiredVel = moveDir * targetSpeed;
    const float accelNorm = PlayerAttributes::Norm(p.profile.attrs.accel);
    const float accelRate = cfg.baseAcceleration * (0.78f + 0.36f * accelNorm);
    const float decelRate = cfg.baseDeceleration * (0.85f + 0.25f * PlayerAttributes::Norm(p.profile.attrs.balance));

    const Vec2 curVel = p.vel.XY();
    const Vec2 dv = desiredVel - curVel;
    const float dvLen = dv.Length();
    const bool accelerating = desiredVel.LengthSq() > curVel.LengthSq();
    const float maxDeltaV = (accelerating ? accelRate : decelRate) * dt;

    if (p.imbalanceTimer <= 0.0f) {
        if (dvLen <= maxDeltaV) {
            p.vel.x = desiredVel.x;
            p.vel.y = desiredVel.y;
        } else if (dvLen > kEpsilon) {
            p.vel.x += (dv.x / dvLen) * maxDeltaV;
            p.vel.y += (dv.y / dvLen) * maxDeltaV;
        }
    }
    p.vel.z = 0.0f;

    // Integrate position and clamp within stadium perimeter
    p.pos += p.vel * dt;
    const float maxX = cfg.HalfLength() + 3.5f;
    const float maxY = cfg.HalfWidth() + 3.5f;
    p.pos.x = ClampVal(p.pos.x, -maxX, maxX);
    p.pos.y = ClampVal(p.pos.y, -maxY, maxY);
    p.pos.z = 0.0f;

    // Visual CoM lean (pitch forward with acceleration/speed, roll into turn!)
    const float yawVel = AngleDiff(prevYaw, p.facingYaw) / (dt > kEpsilon ? dt : 1.0f);
    const float targetRoll = ClampVal(yawVel * (currentSpeed / 10.0f) * 0.09f, -0.32f, 0.32f);
    const float targetPitch = ClampVal((currentSpeed / maxSprint) * 0.22f, 0.0f, 0.25f);
    p.leanRoll = LerpVal(p.leanRoll, targetRoll, ClampVal(dt * 10.0f, 0.0f, 1.0f));
    p.leanPitch = LerpVal(p.leanPitch, targetPitch, ClampVal(dt * 10.0f, 0.0f, 1.0f));

    // Stamina drain / recovery (scaled by player stamina attribute)
    const float stamNorm = PlayerAttributes::Norm(p.profile.attrs.stamina);
    const float drainScale = 1.25f - 0.45f * stamNorm;
    if (p.isSprinting && currentSpeed > maxSprint * 0.72f) {
        p.stamina = ClampVal(p.stamina - cfg.staminaSprintDrainPerSec * drainScale * dt, 0.08f, 1.0f);
    } else if (p.isMatchUp || p.isShielding || p.isSecondManPress) {
        p.stamina = ClampVal(p.stamina - cfg.staminaPressDrainPerSec * drainScale * dt, 0.08f, 1.0f);
    } else if (currentSpeed < maxSprint * 0.45f) {
        p.stamina = ClampVal(p.stamina + cfg.staminaRecoveryPerSec * (0.85f + 0.30f * stamNorm) * dt, 0.08f, 1.0f);
    }

    // Dribble ball attachment & knock-on push
    if (p.hasBall && ball.ownerPlayerId == p.playerId) {
        if (triggerKnockOn && p.knockOnCooldown <= 0.0f && moveMag > 0.1f) {
            // Knock-on touch pushes ball into space ahead so sprinter can chase at full speed
            const Vec2 knockDir = DirFromYaw(p.facingYaw);
            ball.ownerPlayerId = -1;
            p.hasBall = false;
            p.knockOnCooldown = 0.75f;
            p.dribbleTouchCooldown = 0.26f;
            p.kickLegSwing = 0.85f;
            p.kickFootIsRight = (p.profile.foot == PreferredFoot::Right);
            ball.vel = Vec3{knockDir * (cfg.knockOnImpulseSpeed + 0.35f * currentSpeed), 0.18f};
            ball.spin = BallPhysics::MakeKickSpin(knockDir, 0.0f, 6.0f);
            ball.lastTouchPlayerId = p.playerId;
            ball.lastTouchTeam = p.team;
            ball.lastKickKind = BallKickKind::KnockOn;
            ++ball.kickSequenceId;
            ball.timeSinceKick = 0.0f;
        } else {
            // Keep ball naturally at player's feet (tighter during finesse dribble/shielding, further when sprinting)
            const Vec2 fwd = DirFromYaw(p.facingYaw);
            const float tightNorm = PlayerAttributes::Norm(p.profile.attrs.tightPossession);
            float touchLead = 0.48f;
            if (p.isShielding) {
                touchLead = 0.44f;
            } else if (p.isFinesseDribble) {
                touchLead = 0.38f - 0.06f * tightNorm;
            } else if (p.isSprinting) {
                touchLead = 0.68f - 0.12f * tightNorm;
            }
            const Vec2 right{-fwd.y, fwd.x};
            const float footOffset = (p.profile.foot == PreferredFoot::Right) ? 0.14f : -0.14f;
            ball.pos = Vec3{p.pos.XY() + fwd * touchLead + right * footOffset, cfg.ballRadius};
            ball.vel = p.vel;
            ball.spin = BallPhysics::MakeKickSpin(fwd, 0.0f, currentSpeed * 2.2f);
        }
    }
}

float PlayerKinematics::ApplyFirstTouchTrap(PlayerRuntimeState& p,
                                            BallState& ball,
                                            const PhysicsConfig& cfg,
                                            const Vec2& desiredExitDir) {
    const float incomingSpeed = ball.vel.Length();
    const float ctrlNorm = PlayerAttributes::Norm(p.profile.attrs.ballControl);
    const float tightNorm = PlayerAttributes::Norm(p.profile.attrs.tightPossession);

    // Alignment between player facing and incoming ball direction (receiving cleanly facing vs awkward back-to-ball)
    const Vec2 toIncoming = (ball.vel.LengthSq() > 0.25f) ? (ball.vel.XY() * -1.0f).Normalized() : DirFromYaw(p.facingYaw);
    const float facingDot = Vec2::Dot(DirFromYaw(p.facingYaw), toIncoming);
    const float posturePenalty = (facingDot < 0.0f) ? (1.0f + 0.35f * (-facingDot)) : 1.0f;

    // Height difficulty (trapping high bouncing ball is harder than carpet pass)
    const float heightPenalty = 1.0f + ClampVal(ball.pos.z - 0.25f, 0.0f, 1.6f) * 0.40f;

    // Stamina penalty when exhausted
    const float fatiguePenalty = 1.0f + (1.0f - ClampVal(p.stamina, 0.0f, 1.0f)) * 0.30f;

    // High Ball Control / Tight Possession absorbs pace cleanly like elite PES midfielders
    const float skillDamping = 1.35f - 0.72f * (0.65f * ctrlNorm + 0.35f * tightNorm);

    const float bounceDist = ClampVal(
        (cfg.firstTouchBaseBounce * 0.45f + incomingSpeed * cfg.firstTouchSpeedFactor) *
            skillDamping * posturePenalty * heightPenalty * fatiguePenalty,
        0.22f,
        2.60f);

    const Vec2 exitDir = (desiredExitDir.LengthSq() > 0.04f) ? desiredExitDir.Normalized() : DirFromYaw(p.facingYaw);
    p.kickLegSwing = 0.65f;
    p.kickFootIsRight = (p.profile.foot == PreferredFoot::Right);
    ball.lastTouchPlayerId = p.playerId;
    ball.lastTouchTeam = p.team;

    // Heavy touch if bounce distance exceeds tight control threshold
    if (bounceDist > 1.05f && incomingSpeed > 13.5f) {
        ball.ownerPlayerId = -1;
        p.hasBall = false;
        p.firstTouchLockTimer = 0.12f;
        p.dribbleTouchCooldown = 0.20f;
        const float exitSpeed = ClampVal(bounceDist * 3.8f, 3.2f, 9.5f);
        ball.pos = Vec3{p.pos.XY() + exitDir * 0.55f, cfg.ballRadius + 0.04f};
        ball.vel = Vec3{exitDir * exitSpeed, ClampVal(ball.pos.z * 0.35f, 0.0f, 1.2f)};
        ball.spin = BallPhysics::MakeKickSpin(exitDir, 0.0f, 4.0f);
        ball.lastKickKind = BallKickKind::DribbleTouch;
        ++ball.kickSequenceId;
        ball.timeSinceKick = 0.0f;
    } else {
        // Cushioned first touch cleanly into stride!
        ball.ownerPlayerId = p.playerId;
        p.hasBall = true;
        p.firstTouchLockTimer = ClampVal(0.03f + bounceDist * 0.05f, 0.02f, 0.14f);
        ball.pos = Vec3{p.pos.XY() + exitDir * ClampVal(bounceDist * 0.55f, 0.38f, 0.65f), cfg.ballRadius};
        ball.vel = p.vel;
        ball.isShotInFlight = false;
    }

    return bounceDist;
}

}  // namespace lainfun
