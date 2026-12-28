#include "LainFunSimCore/PhysicalDefense.h"

#include <cmath>

namespace lainfun {

namespace {

bool IsInsideOpponentPenaltyBox(const Vec2& spot, TeamSide foulingTeam, float homeAttackDirX, const PhysicsConfig& cfg) {
    // If foulingTeam is defending its own goal:
    // Home defends goal at -homeAttackDirX * HalfLength
    const float foulingTeamAttackX = (foulingTeam == TeamSide::Home) ? homeAttackDirX : -homeAttackDirX;
    const float ownGoalX = -foulingTeamAttackX * cfg.HalfLength();
    const float distFromOwnGoalLine = std::fabs(spot.x - ownGoalX);
    return (distFromOwnGoalLine <= cfg.penaltyAreaLength) &&
           (std::fabs(spot.y) <= cfg.penaltyAreaWidth * 0.5f);
}

}  // namespace

bool PhysicalDefense::TryStartSlideTackle(PlayerRuntimeState& defender,
                                          const Vec2& dir,
                                          const PhysicsConfig& cfg) {
    if (!defender.IsActiveOnPitch() || defender.hasBall || defender.slideTackleTimer > 0.0f ||
        defender.actionCooldown > 0.0f || defender.imbalanceTimer > 0.0f) {
        return false;
    }
    const Vec2 slideVec = (dir.LengthSq() > 0.04f) ? dir.Normalized() : DirFromYaw(defender.facingYaw);
    defender.slideDir = slideVec;
    defender.slideTackleTimer = cfg.slideTackleDurationSec;
    defender.slideHitBall = false;
    defender.actionCooldown = 1.05f;
    defender.facingYaw = YawFromDir(slideVec);
    defender.stamina = ClampVal(defender.stamina - 0.035f, 0.08f, 1.0f);
    return true;
}

bool PhysicalDefense::TryMatchUpIntercept(PlayerRuntimeState& defender,
                                          BallState& ball,
                                          const PhysicsConfig& cfg,
                                          DeterministicRng& rng) {
    if (!defender.IsActiveOnPitch() || !defender.isMatchUp || defender.hasBall ||
        defender.dribbleTouchCooldown > 0.0f || ball.ownerPlayerId >= 0) {
        return false;
    }
    if (ball.lastTouchPlayerId == defender.playerId && ball.timeSinceKick < 0.25f) {
        return false;
    }
    // Require ball to actually travel briefly off passer's boot unless colliding dead-center with defender body
    const Vec2 toBall = ball.pos.XY() - defender.pos.XY();
    const float dist = toBall.Length();
    if (ball.timeSinceKick < 0.07f && dist > 0.65f) {
        return false;
    }
    if (defender.lastInterceptCheckSeq == ball.kickSequenceId) {
        return false;
    }
    // Cannot intercept overhead lofted balls above chest/head reach
    if (ball.pos.z > 1.72f) return false;

    if (dist > cfg.matchUpInterceptRadius) return false;

    // Check cone alignment with defender facing direction
    const Vec2 fwd = DirFromYaw(defender.facingYaw);
    const Vec2 dirToBall = (dist > kEpsilon) ? (toBall / dist) : fwd;
    const float cosAng = ClampVal(Vec2::Dot(fwd, dirToBall), -1.0f, 1.0f);
    const float angleDeg = RadToDeg(std::acos(cosAng));
    if (angleDeg > cfg.matchUpConeHalfAngleDeg) return false;

    // Ball must actually cross defender's realistic leg-reach corridor (prevents giant forcefield steals!)
    const float ballSpeed = ball.vel.XY().Length();
    if (ballSpeed > 4.0f) {
        const Vec2 prevBall = ball.pos.XY() - ball.vel.XY() * 0.05f;
        const Vec2 nextBall = ball.pos.XY() + ball.vel.XY() * 0.05f;
        const float corridorDist = PointToSegmentDistance2D(defender.pos.XY(), prevBall, nextBall);
        if (corridorDist > cfg.matchUpInterceptRadius * 0.72f) {
            return false;
        }
    }

    defender.lastInterceptCheckSeq = ball.kickSequenceId;

    // Interception probability scales with Defensive Awareness, Tackling, proximity & ball pace
    const float defNorm = PlayerAttributes::Norm(defender.profile.attrs.defAwareness);
    const float tklNorm = PlayerAttributes::Norm(defender.profile.attrs.tackling);
    const float pacePenalty = ClampVal((ballSpeed - 13.0f) / 24.0f, 0.0f, 0.45f);
    const float distFactor = ClampVal(1.0f - (dist / cfg.matchUpInterceptRadius) * 0.40f, 0.40f, 1.0f);
    const float angleBonus = 1.0f - (angleDeg / cfg.matchUpConeHalfAngleDeg) * 0.28f;
    const float heightPenalty = (ball.pos.z > 0.9f) ? 0.22f : 0.0f;

    const float interceptProb = ClampVal(
        (0.56f + 0.36f * (0.55f * defNorm + 0.45f * tklNorm)) * distFactor * angleBonus - pacePenalty - heightPenalty,
        0.15f,
        0.92f);

    if (rng.NextUnit() > interceptProb) {
        return false;
    }

    defender.kickLegSwing = 0.85f;
    ball.lastTouchPlayerId = defender.playerId;
    ball.lastTouchTeam = defender.team;
    ball.isShotInFlight = false;
    ball.timeSinceKick = 0.0f;
    ++ball.kickSequenceId;

    // Clean trap on slower passes; realistic deflection block on bullet shots/stunning passes!
    if (ballSpeed < 19.0f && ball.pos.z < 0.85f) {
        ball.ownerPlayerId = defender.playerId;
        defender.hasBall = true;
        ball.pos = Vec3{defender.pos.XY() + fwd * 0.52f, cfg.ballRadius};
        ball.vel = defender.vel;
        ball.spin = {0.0f, 0.0f, 0.0f};
        ball.lastKickKind = BallKickKind::DribbleTouch;
    } else {
        const Vec2 deflectDir = (fwd + Vec2{rng.NextRange(-0.4f, 0.4f), rng.NextRange(-0.4f, 0.4f)}).Normalized();
        ball.ownerPlayerId = -1;
        ball.vel = Vec3{deflectDir * (ballSpeed * 0.38f + 2.5f), ClampVal(ball.pos.z * 0.5f + 1.2f, 0.4f, 3.2f)};
        ball.spin = BallPhysics::MakeKickSpin(deflectDir, rng.NextRange(-6.0f, 6.0f), 4.0f);
        ball.lastKickKind = BallKickKind::DribbleTouch;
        defender.dribbleTouchCooldown = 0.25f;
    }
    return true;
}

DefenseEvent PhysicalDefense::ResolveDefensiveContests(std::array<PlayerRuntimeState, 22>& players,
                                                       BallState& ball,
                                                       const PhysicsConfig& cfg,
                                                       float homeAttackDirX,
                                                       DeterministicRng& rng,
                                                       const std::array<bool, 22>& pressRequested) {
    DefenseEvent ev;

    // 1) Loose ball Match-up interception checks
    if (ball.ownerPlayerId < 0) {
        for (auto& def : players) {
            if (!def.IsActiveOnPitch() || def.IsGoalkeeper()) continue;
            if (def.isMatchUp && def.team != ball.lastTouchTeam) {
                if (TryMatchUpIntercept(def, ball, cfg, rng)) {
                    ev.interceptedByMatchUp = true;
                    ev.defenderId = def.playerId;
                    return ev;
                }
            }
        }
        return ev;
    }

    PlayerRuntimeState& carrier = players[ball.ownerPlayerId];
    if (!carrier.IsActiveOnPitch()) return ev;

    // 2) Active slide tackles & shoulder/standing physical contests against carrier
    for (auto& def : players) {
        if (!def.IsActiveOnPitch() || def.team == carrier.team || def.IsGoalkeeper()) continue;
        if (def.imbalanceTimer > 0.0f) continue;

        const Vec2 defToCarrier = carrier.pos.XY() - def.pos.XY();
        const float distToCarrier = defToCarrier.Length();
        const float distToBall = Vec2::Distance(def.pos.XY(), ball.pos.XY());

        // 2a) Active slide tackle
        if (def.slideTackleTimer > 0.0f) {
            if (!def.slideHitBall && distToBall < 1.05f && ball.pos.z < 0.7f) {
                // Clean ball-first slide tackle!
                def.slideHitBall = true;
                carrier.hasBall = false;
                ball.ownerPlayerId = -1;
                ball.vel = Vec3{def.slideDir * 9.5f, 0.6f};
                ball.lastTouchPlayerId = def.playerId;
                ball.lastTouchTeam = def.team;
                ball.lastKickKind = BallKickKind::DribbleTouch;
                ++ball.kickSequenceId;
                ball.timeSinceKick = 0.0f;
                carrier.imbalanceTimer = cfg.imbalanceDurationSec * 0.75f;
                carrier.imbalanceVel = def.slideDir * 2.5f;
                carrier.dribbleTouchCooldown = 0.40f;

                ev.tackledCleanly = true;
                ev.defenderId = def.playerId;
                ev.victimId = carrier.playerId;
                return ev;
            }
            if (!def.slideHitBall && distToCarrier < 0.88f) {
                // Late man-first slide tackle => Foul + Card!
                const Vec2 carrierFwd = DirFromYaw(carrier.facingYaw);
                const float behindDot = Vec2::Dot(def.slideDir, carrierFwd);
                const bool fromBehind = (behindDot > 0.55f);

                ev.foulCommitted = true;
                ev.defenderId = def.playerId;
                ev.victimId = carrier.playerId;
                ev.foulSpot = carrier.pos.XY();
                ev.insidePenaltyBox = IsInsideOpponentPenaltyBox(ev.foulSpot, def.team, homeAttackDirX, cfg);
                ev.redCard = fromBehind && (rng.NextUnit() < 0.35f);
                ev.yellowCard = !ev.redCard && (fromBehind || rng.NextUnit() < 0.65f);
                carrier.imbalanceTimer = cfg.imbalanceDurationSec;
                carrier.imbalanceVel = def.slideDir * 3.2f;
                return ev;
            }
            continue;
        }

        // 2b) Shoulder-to-shoulder physical contest / shielding hold-up / standing tackle
        if (distToCarrier > cfg.shoulderContestRange || def.actionCooldown > 0.0f) continue;

        const bool pressing = pressRequested[def.playerId] || def.isMatchUp || def.isSecondManPress;
        if (!pressing && distToCarrier > 0.86f) continue;

        const Vec2 carrierFwd = DirFromYaw(carrier.facingYaw);
        const Vec2 approachDir = (distToCarrier > kEpsilon) ? (defToCarrier / distToCarrier) : DirFromYaw(def.facingYaw);
        const float behindDot = Vec2::Dot(approachDir, carrierFwd);  // +1 = attacking from straight behind carrier
        const bool fromBehind = (behindDot > 0.68f);

        const float carPhys = PlayerAttributes::Norm(carrier.profile.attrs.physical);
        const float carBal = PlayerAttributes::Norm(carrier.profile.attrs.balance);
        const float carTight = PlayerAttributes::Norm(carrier.profile.attrs.tightPossession);

        const float defPhys = PlayerAttributes::Norm(def.profile.attrs.physical);
        const float defTkl = PlayerAttributes::Norm(def.profile.attrs.tackling);
        const float defAwr = PlayerAttributes::Norm(def.profile.attrs.defAwareness);

        float carrierScore = (0.50f * carPhys + 0.32f * carBal + 0.18f * carTight) * (0.85f + 0.15f * carrier.stamina);
        if (carrier.isShielding) {
            carrierScore *= cfg.shieldingStrengthBonus;
        }
        if (carrier.isFinesseDribble) {
            carrierScore *= 1.08f;
        }

        float defScore = (0.42f * defPhys + 0.40f * defTkl + 0.18f * defAwr) * (0.85f + 0.15f * def.stamina);
        if (def.isMatchUp) defScore *= 1.12f;
        if (pressRequested[def.playerId]) defScore *= 1.10f;
        if (fromBehind) defScore *= 0.72f;  // Harder to cleanly win ball through carrier's back!

        const float delta = defScore - carrierScore + rng.NextRange(-0.14f, 0.14f);
        def.actionCooldown = 0.42f;

        if (fromBehind && pressRequested[def.playerId] && delta < -0.10f && rng.NextUnit() < 0.24f) {
            // Clumsy barge from behind => Foul!
            ev.foulCommitted = true;
            ev.defenderId = def.playerId;
            ev.victimId = carrier.playerId;
            ev.foulSpot = carrier.pos.XY();
            ev.insidePenaltyBox = IsInsideOpponentPenaltyBox(ev.foulSpot, def.team, homeAttackDirX, cfg);
            ev.yellowCard = (rng.NextUnit() < 0.28f);
            carrier.imbalanceTimer = cfg.imbalanceDurationSec * 0.85f;
            carrier.imbalanceVel = approachDir * 2.2f;
            return ev;
        }

        if (delta > 0.05f) {
            // Defender wins physical contest & steals possession cleanly!
            carrier.hasBall = false;
            carrier.dribbleTouchCooldown = 0.45f;
            carrier.imbalanceTimer = cfg.imbalanceDurationSec * ClampVal(0.65f + delta, 0.55f, 1.1f);
            carrier.imbalanceVel = approachDir * 2.4f;

            def.hasBall = true;
            def.kickLegSwing = 0.75f;
            ball.ownerPlayerId = def.playerId;
            ball.lastTouchPlayerId = def.playerId;
            ball.lastTouchTeam = def.team;
            ball.lastKickKind = BallKickKind::DribbleTouch;
            ball.pos = Vec3{def.pos.XY() + DirFromYaw(def.facingYaw) * 0.50f, cfg.ballRadius};
            ball.vel = def.vel;
            ++ball.kickSequenceId;
            ball.timeSinceKick = 0.0f;

            ev.tackledCleanly = true;
            ev.defenderId = def.playerId;
            ev.victimId = carrier.playerId;
            return ev;
        } else {
            // Carrier holds off defender (classic PES shielding & body balance!)
            def.imbalanceTimer = cfg.imbalanceDurationSec * 0.60f;
            def.imbalanceVel = (approachDir * -1.0f) * 2.0f;
        }
    }

    return ev;
}

}  // namespace lainfun
