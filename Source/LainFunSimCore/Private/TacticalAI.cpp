#include "LainFunSimCore/TacticalAI.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace lainfun {

Vec2 TacticalAI::GetFormationBaseSlot(FormationId formation, int slotIndex) {
    // x in [-0.95..+0.85] when attacking +X, y in [-0.85..+0.85]
    if (slotIndex == 0) return {-0.92f, 0.0f};  // GK

    switch (formation) {
        case FormationId::F433: {
            static constexpr Vec2 kSlots[11] = {
                {-0.92f,  0.00f},  // 0 GK
                {-0.54f,  0.72f},  // 1 RB
                {-0.60f,  0.25f},  // 2 RCB
                {-0.60f, -0.25f},  // 3 LCB
                {-0.54f, -0.72f},  // 4 LB
                {-0.26f,  0.00f},  // 5 DMF
                {-0.05f,  0.34f},  // 6 RCM
                { 0.08f, -0.30f},  // 7 LCM/AMF
                { 0.44f,  0.68f},  // 8 RWF
                { 0.56f,  0.00f},  // 9 CF
                { 0.44f, -0.68f},  // 10 LWF
            };
            return kSlots[ClampInt(slotIndex, 0, 10)];
        }
        case FormationId::F4231: {
            static constexpr Vec2 kSlots[11] = {
                {-0.92f,  0.00f},  // 0 GK
                {-0.56f,  0.72f},  // 1 RB
                {-0.62f,  0.24f},  // 2 RCB
                {-0.62f, -0.24f},  // 3 LCB
                {-0.56f, -0.72f},  // 4 LB
                {-0.28f,  0.24f},  // 5 RDMF
                {-0.28f, -0.24f},  // 6 LDMF
                { 0.24f,  0.66f},  // 7 RAM/RW
                { 0.22f,  0.00f},  // 8 CAM
                { 0.24f, -0.66f},  // 9 LAM/LW
                { 0.58f,  0.00f},  // 10 CF
            };
            return kSlots[ClampInt(slotIndex, 0, 10)];
        }
        case FormationId::F352: {
            static constexpr Vec2 kSlots[11] = {
                {-0.92f,  0.00f},  // 0 GK
                {-0.60f,  0.46f},  // 1 RCB
                {-0.64f,  0.00f},  // 2 CCB
                {-0.60f, -0.46f},  // 3 LCB
                {-0.02f,  0.78f},  // 4 RWB/RMF
                {-0.10f,  0.28f},  // 5 RCM
                {-0.26f,  0.00f},  // 6 DMF
                {-0.10f, -0.28f},  // 7 LCM
                {-0.02f, -0.78f},  // 8 LWB/LMF
                { 0.52f,  0.26f},  // 9 RCF
                { 0.52f, -0.26f},  // 10 LCF
            };
            return kSlots[ClampInt(slotIndex, 0, 10)];
        }
    }
    return {0.0f, 0.0f};
}

Vec2 TacticalAI::ComputeFormationAnchor(FormationId formation,
                                        TeamPlaystyle playstyle,
                                        int slotIndex,
                                        float attackDirX,
                                        bool teamHasBall,
                                        const Vec2& ballPos,
                                        float offsideTrapTimer,
                                        float counterSurgeTimer,
                                        const PhysicsConfig& cfg) {
    const Vec2 base = GetFormationBaseSlot(formation, slotIndex);
    const float halfL = cfg.HalfLength();
    const float halfW = cfg.HalfWidth();

    // Base world coords oriented in team's attacking direction
    float x = base.x * halfL * 0.78f * attackDirX;
    float y = base.y * halfW * 0.86f;

    if (slotIndex == 0) {
        return {-attackDirX * (halfL - 3.5f), ClampVal(ballPos.y * 0.14f, -3.5f, 3.5f)};
    }

    // Playstyle block shifts & compactness (realistic modern defensive line heights)
    float lineShiftX = 0.0f;
    float widthScale = 1.0f;
    float ballFollowX = 0.42f;
    float ballFollowY = 0.28f;

    switch (playstyle) {
        case TeamPlaystyle::Possession:
            lineShiftX = teamHasBall ? 14.0f : 6.0f;
            widthScale = teamHasBall ? 1.06f : 0.85f;
            ballFollowX = 0.46f;
            ballFollowY = 0.30f;
            break;
        case TeamPlaystyle::QuickCounter:
            lineShiftX = teamHasBall ? (counterSurgeTimer > 0.0f ? 17.5f : 11.5f) : -2.5f;
            widthScale = teamHasBall ? 0.96f : 0.78f;
            ballFollowX = 0.42f;
            ballFollowY = 0.24f;
            break;
        case TeamPlaystyle::HighPress:
            lineShiftX = teamHasBall ? 16.0f : 13.5f;
            widthScale = teamHasBall ? 1.00f : 0.74f;  // Compact ball-side horizontal overload!
            ballFollowX = 0.48f;
            ballFollowY = 0.38f;
            break;
    }

    // Ball-driven team shape slide (classic modern zonal shifting)
    x += attackDirX * lineShiftX + ballPos.x * ballFollowX;
    y = y * widthScale + ballPos.y * ballFollowY;

    // Defenders push up decisively when manual Offside Trap is triggered!
    const bool isDefenderSlot = (base.x < -0.42f);
    if (isDefenderSlot && !teamHasBall && offsideTrapTimer > 0.0f) {
        x += attackDirX * cfg.offsideTrapPushMeters;
    }

    // Forwards surge forward into space during Quick Counter transition
    const bool isForwardSlot = (base.x > 0.20f);
    if (isForwardSlot && teamHasBall && playstyle == TeamPlaystyle::QuickCounter && counterSurgeTimer > 0.0f) {
        x += attackDirX * 7.5f;
    }

    x = ClampVal(x, -halfL + 3.0f, halfL - 3.0f);
    y = ClampVal(y, -halfW + 2.5f, halfW - 2.5f);
    return {x, y};
}

float TacticalAI::ComputeOffsideLineX(TeamSide defendingTeam,
                                      float defendingTeamAttackDirX,
                                      const std::array<PlayerRuntimeState, 22>& players,
                                      const PhysicsConfig& cfg) {
    // Defending team's goal is at -defendingTeamAttackDirX * HalfLength
    // Offside line = 2nd closest defender to their own goal line
    std::vector<float> distsFromOwnGoal;
    distsFromOwnGoal.reserve(11);
    const float ownGoalX = -defendingTeamAttackDirX * cfg.HalfLength();

    for (const auto& p : players) {
        if (!p.IsActiveOnPitch() || p.team != defendingTeam) continue;
        distsFromOwnGoal.push_back(std::fabs(p.pos.x - ownGoalX));
    }

    if (distsFromOwnGoal.size() < 2) {
        return ownGoalX;
    }
    std::sort(distsFromOwnGoal.begin(), distsFromOwnGoal.end());
    const float secondLastDist = distsFromOwnGoal[1];
    return ownGoalX + defendingTeamAttackDirX * secondLastDist;
}

int TacticalAI::SelectBestDefender(TeamSide team,
                                   const BallState& ball,
                                   const std::array<PlayerRuntimeState, 22>& players,
                                   int excludePlayerId) {
    int bestId = -1;
    float bestScore = 1e9f;
    const Vec2 ballTarget = (ball.ownerPlayerId >= 0) ? ball.pos.XY() : ball.predictedLandingPos.XY();

    for (const auto& p : players) {
        if (!p.IsActiveOnPitch() || p.team != team || p.IsGoalkeeper() || p.playerId == excludePlayerId) {
            continue;
        }
        const float dist = Vec2::Distance(p.pos.XY(), ballTarget);
        const float score = dist - (p.imbalanceTimer > 0.0f ? -4.0f : 0.0f);
        if (score < bestScore) {
            bestScore = score;
            bestId = p.playerId;
        }
    }
    return bestId;
}

PlayerInputFrame TacticalAI::ComputeAIInput(PlayerRuntimeState& player,
                                            const std::array<PlayerRuntimeState, 22>& players,
                                            BallState& ball,
                                            const TeamTacticalState& ownTactics,
                                            const TeamTacticalState& oppTactics,
                                            float attackDirX,
                                            AIDifficulty difficulty,
                                            const PhysicsConfig& cfg,
                                            DeterministicRng& rng,
                                            float /*dt*/,
                                            bool& outWantsPress,
                                            bool& outWantsSlide,
                                            KickExecutionEvent& outKickEvent) {
    PlayerInputFrame in;
    in.isDigitalInput = false;
    outWantsPress = false;
    outWantsSlide = false;
    outKickEvent = KickExecutionEvent{};

    if (!player.IsActiveOnPitch() || player.IsGoalkeeper()) {
        return in;
    }

    const float diffSkill = (difficulty == AIDifficulty::Beginner) ? 0.55f
                          : (difficulty == AIDifficulty::Standard) ? 0.80f : 1.0f;

    const bool ownTeamHasBall = (ball.ownerPlayerId >= 0 && players[ball.ownerPlayerId].team == player.team);
    const Vec2 ownAnchor = ComputeFormationAnchor(
        ownTactics.formation, ownTactics.playstyle, player.slotIndex, attackDirX,
        ownTeamHasBall, ball.pos.XY(), ownTactics.offsideTrapTimer, ownTactics.counterSurgeTimer, cfg);
    player.formationAnchor = ownAnchor;

    const float oppGoalX = attackDirX * cfg.HalfLength();
    const Vec2 oppGoalPos{oppGoalX, 0.0f};

    // =========================================================================
    // CASE 1: THIS AI PLAYER HAS THE BALL -> Shoot / Through / Pass / Dribble
    // =========================================================================
    if (player.hasBall && ball.ownerPlayerId == player.playerId) {
        const float distToGoal = Vec2::Distance(player.pos.XY(), oppGoalPos);
        const float angleToGoalCenter = std::fabs(std::atan2(player.pos.y, std::fabs(oppGoalX - player.pos.x)));

        // Evaluate closest defender pressure & whether lane ahead toward goal is wide open (breakaway!)
        float nearestOppDist = 99.0f;
        float nearestFrontOppDist = 99.0f;
        Vec2 nearestOppPos{0.0f, 0.0f};
        const Vec2 toGoalDir = (oppGoalPos - player.pos.XY()).Normalized();
        for (const auto& opp : players) {
            if (!opp.IsActiveOnPitch() || opp.team == player.team || opp.IsGoalkeeper()) continue;
            const Vec2 rel = opp.pos.XY() - player.pos.XY();
            const float d = rel.Length();
            if (d < nearestOppDist) {
                nearestOppDist = d;
                nearestOppPos = opp.pos.XY();
            }
            if (d > kEpsilon && Vec2::Dot(rel / d, toGoalDir) > 0.35f && d < nearestFrontOppDist) {
                nearestFrontOppDist = d;
            }
        }

        // 1A) Shooting decision in/around box (check shot corridor isn't immediately blocked by a defender's shins!)
        const float shootRange = (ownTactics.playstyle == TeamPlaystyle::QuickCounter) ? 26.5f : 24.5f;
        if (distToGoal < shootRange && angleToGoalCenter < DegToRad(62.0f) && player.firstTouchLockTimer <= 0.0f) {
            bool shotBlocked = false;
            const Vec2 shotRayEnd = player.pos.XY() + toGoalDir * std::min(distToGoal, 7.0f);
            for (const auto& opp : players) {
                if (!opp.IsActiveOnPitch() || opp.team == player.team || opp.IsGoalkeeper()) continue;
                float t = 0.0f;
                const float d = PointToSegmentDistance2D(opp.pos.XY(), player.pos.XY(), shotRayEnd, &t);
                if (t > 0.05f && t < 0.95f && d < 1.05f) {
                    shotBlocked = true;
                    break;
                }
            }

            if (!shotBlocked) {
                const bool insideBox = (distToGoal < 16.5f);
                const float shootTrigger = insideBox
                    ? (0.22f * diffSkill)
                    : ((1.0f - distToGoal / shootRange) * 0.09f * diffSkill);
                if (rng.NextUnit() < shootTrigger) {
                    const bool useFinesse = (distToGoal > 10.5f && distToGoal < 22.5f && player.profile.attrs.curl >= 78 && rng.NextUnit() < 0.50f);
                    const bool useStunning = (!useFinesse && distToGoal > 16.0f && nearestOppDist > 2.8f && rng.NextUnit() < 0.30f);
                    const float aimCornerY = (player.pos.y >= 0.0f ? -0.84f : 0.84f) * (rng.NextUnit() < 0.80f ? 1.0f : -0.70f);
                    const Vec2 aimDir = Vec2{attackDirX, aimCornerY}.Normalized();
                    const float power = ClampVal(LerpVal(0.48f, 0.78f, distToGoal / 24.0f), 0.46f, 0.80f);
                    outKickEvent = PassAndShot::ExecuteShot(player, power, useStunning, useFinesse, false, aimDir, attackDirX, ball, cfg, rng);
                    return in;
                }
            }
        }

        // 1B) Passing / Crossing / Through ball evaluation
        int bestMateId = -1;
        ActionChargeType bestPassType = ActionChargeType::ShortPass;
        float bestPassValue = -1e9f;
        Vec2 bestAimDir{attackDirX, 0.0f};
        float bestPower = 0.45f;
        float bestForwardGain = 0.0f;

        for (const auto& mate : players) {
            if (!mate.IsActiveOnPitch() || mate.team != player.team || mate.playerId == player.playerId || mate.IsGoalkeeper()) {
                continue;
            }
            const Vec2 toMate = mate.pos.XY() - player.pos.XY();
            const float dist = toMate.Length();
            if (dist < 5.0f || dist > 40.0f) continue;

            // Avoid passing to blatantly offside teammates
            const bool mateInOppHalf = (mate.pos.x * attackDirX > 0.0f);
            const bool mateAheadBall = (mate.pos.x * attackDirX > player.pos.x * attackDirX + 0.3f);
            const bool mateOffside = mateInOppHalf && mateAheadBall &&
                                     (mate.pos.x * attackDirX > oppTactics.offsideLineX * attackDirX + 0.15f);
            if (mateOffside) continue;

            // Evaluate passing lane safety
            float minLaneDist = 10.0f;
            float mateSpace = 10.0f;
            for (const auto& opp : players) {
                if (!opp.IsActiveOnPitch() || opp.team == player.team) continue;
                float t = 0.0f;
                const float ld = PointToSegmentDistance2D(opp.pos.XY(), player.pos.XY(), mate.pos.XY(), &t);
                if (t > 0.08f && t < 0.94f && ld < minLaneDist) minLaneDist = ld;
                const float md = Vec2::Distance(opp.pos.XY(), mate.pos.XY());
                if (md < mateSpace) mateSpace = md;
            }

            const float forwardGain = (mate.pos.x - player.pos.x) * attackDirX;
            const bool isCross = (std::fabs(player.pos.y) > 18.0f) && (std::fabs(oppGoalX - player.pos.x) < 26.0f) &&
                                 (std::fabs(mate.pos.y) < 13.0f) && (std::fabs(oppGoalX - mate.pos.x) < 18.0f);

            ActionChargeType pType = ActionChargeType::ShortPass;
            float score = 0.0f;

            if (isCross) {
                pType = ActionChargeType::LoftedPass;
                score = 32.0f + mateSpace * 1.8f - dist * 0.10f;
            } else if (forwardGain > 4.0f && mateSpace > 1.8f && (minLaneDist > 1.4f || dist > 18.0f)) {
                // Allow lofted through ball over a high press line if ground lane is crowded!
                if (minLaneDist <= 1.8f && dist > 16.0f) {
                    pType = ActionChargeType::LoftedPass;
                } else {
                    pType = (ownTactics.playstyle == TeamPlaystyle::QuickCounter || forwardGain > 9.5f)
                                ? ActionChargeType::ThroughPass : ActionChargeType::ShortPass;
                }
                const float counterBonus = (ownTactics.playstyle == TeamPlaystyle::QuickCounter) ? 7.0f : 0.0f;
                score = forwardGain * 1.45f + minLaneDist * 1.9f + mateSpace * 1.5f + counterBonus;
            } else if (minLaneDist > 2.0f && dist < 24.0f && (nearestOppDist < 5.0f || forwardGain > -2.0f)) {
                pType = ActionChargeType::ShortPass;
                const float possBonus = (ownTactics.playstyle == TeamPlaystyle::Possession) ? 4.5f : 0.0f;
                score = forwardGain * 0.85f + minLaneDist * 2.0f + mateSpace * 1.2f + possBonus - dist * 0.08f;
            } else {
                continue;
            }

            if (score > bestPassValue) {
                bestPassValue = score;
                bestMateId = mate.playerId;
                bestPassType = pType;
                bestAimDir = toMate / dist;
                bestPower = ClampVal(dist / 32.0f, 0.30f, 0.88f);
                bestForwardGain = forwardGain;
            }
        }

        // Realistic carrier tempo: drive into open space when unchallenged, pass cleanly under pressure or on killer progressive lanes!
        const bool hasBreakawayLane = (nearestFrontOppDist > 6.5f) && (distToGoal < 50.0f);
        const float basePassFreq = (ownTactics.playstyle == TeamPlaystyle::Possession) ? 0.022f
                                 : (ownTactics.playstyle == TeamPlaystyle::QuickCounter) ? 0.018f : 0.016f;
        const float progressiveBonus = (bestForwardGain > 6.0f || bestPassType == ActionChargeType::LoftedPass) ? 0.055f : 0.0f;
        const float pressureBoost = (nearestOppDist < 3.2f) ? 0.22f : ((nearestOppDist < 5.2f) ? 0.055f : 0.0f);
        const float finalPassProb = (hasBreakawayLane && bestPassType != ActionChargeType::LoftedPass && nearestOppDist > 3.0f)
            ? 0.004f
            : (basePassFreq + progressiveBonus + pressureBoost) * diffSkill;

        if (bestMateId >= 0 && player.firstTouchLockTimer <= 0.0f && rng.NextUnit() < finalPassProb) {
            const bool stunning = (bestPassType == ActionChargeType::LoftedPass && rng.NextUnit() < 0.30f);
            outKickEvent = PassAndShot::ExecutePass(player, bestPassType, bestPower, stunning, bestAimDir, ball, players, cfg, rng);
            return in;
        }

        // Under extreme pressure near own goal -> clear safely!
        const float distOwnGoal = std::fabs(player.pos.x - (-attackDirX * cfg.HalfLength()));
        if (distOwnGoal < 16.0f && nearestOppDist < 2.2f && bestMateId < 0) {
            outKickEvent = PassAndShot::ExecuteClearance(player, attackDirX, ball, cfg, rng);
            return in;
        }

        // 1C) Dribble aggressively around pressure toward goal (evasive lateral cut + sprint into space)
        Vec2 desiredDir = toGoalDir;
        if (nearestOppDist < 5.0f) {
            const Vec2 awayFromOpp = (player.pos.XY() - nearestOppPos).Normalized();
            // Sidestep perpendicular to opponent while maintaining forward momentum toward goal!
            const Vec2 tangent = (player.pos.y >= nearestOppPos.y) ? Vec2{attackDirX * 0.65f, 0.76f} : Vec2{attackDirX * 0.65f, -0.76f};
            desiredDir = (toGoalDir * 0.55f + tangent * 0.50f + awayFromOpp * 0.25f).Normalized();
            if (nearestOppDist < 1.75f && player.profile.attrs.physical >= 78) {
                in.matchUpShieldHeld = true;
            }
        }
        in.moveX = desiredDir.x;
        in.moveY = desiredDir.y;
        in.sprintValue = (nearestFrontOppDist > 4.2f && player.stamina > 0.25f) ? 0.96f
                       : ((nearestOppDist > 3.0f && player.stamina > 0.30f) ? 0.82f : 0.0f);
        player.aiTargetPos = player.pos.XY() + desiredDir * 8.5f;
        return in;
    }

    // =========================================================================
    // CASE 2: LOOSE BALL, PASS RECEPTION, IN-FLIGHT MATCH-UP & DYNAMIC VOLLEY
    // =========================================================================
    if (ball.ownerPlayerId < 0) {
        if (PassAndShot::IsDynamicVolleyEligible(player, ball, cfg) &&
            Vec2::Distance(player.pos.XY(), oppGoalPos) < 22.0f &&
            (ball.lastTouchTeam == player.team) &&
            rng.NextUnit() < 0.70f * diffSkill) {
            const Vec2 aimDir = (oppGoalPos - player.pos.XY()).Normalized();
            outKickEvent = PassAndShot::ExecuteShot(player, 0.72f, false, false, true, aimDir, attackDirX, ball, cfg, rng);
            return in;
        }

        // 2A) Intended teammate receiver actively meets the incoming pass cleanly!
        if (ball.lastTouchTeam == player.team && ball.intendedReceiverId == player.playerId) {
            const Vec2 ballV = ball.vel.XY();
            const float ballSpd = ballV.Length();
            Vec2 meetPoint = ball.pos.XY();
            if (ballSpd > 2.0f) {
                const Vec2 rayEnd = ball.pos.XY() + ballV * 1.4f;
                float t = 0.0f;
                PointToSegmentDistance2D(player.pos.XY(), ball.pos.XY(), rayEnd, &t);
                meetPoint = ball.pos.XY() + (rayEnd - ball.pos.XY()) * ClampVal(t, 0.15f, 0.85f);
            }
            player.aiTargetPos = meetPoint;
            const Vec2 toMeet = meetPoint - player.pos.XY();
            const float d = toMeet.Length();
            if (d > 0.25f) {
                const Vec2 dir = toMeet / d;
                in.moveX = dir.x;
                in.moveY = dir.y;
                in.sprintValue = (d > 2.2f) ? 0.96f : 0.40f;
            }
            return in;
        }

        // 2B) Opposing defender already near an in-flight pass corridor engages Match-up to intercept!
        if (ball.lastTouchTeam != player.team && ball.vel.XY().Length() > 5.0f && ball.pos.z < 1.85f) {
            const Vec2 rayEnd = ball.pos.XY() + ball.vel.XY() * 0.70f;
            float segT = 0.0f;
            const float laneDist = PointToSegmentDistance2D(player.pos.XY(), ball.pos.XY(), rayEnd, &segT);
            if (segT > 0.08f && segT < 0.90f && laneDist < 2.2f) {
                const Vec2 cutPoint = ball.pos.XY() + (rayEnd - ball.pos.XY()) * segT;
                player.aiTargetPos = cutPoint;
                const Vec2 toCut = cutPoint - player.pos.XY();
                const float d = toCut.Length();
                if (d > 0.15f) {
                    const Vec2 dir = toCut / d;
                    in.moveX = dir.x;
                    in.moveY = dir.y;
                }
                in.matchUpShieldHeld = true;
                return in;
            }
        }

        // 2C) Otherwise closest player chases loose ball
        const int closestOwn = SelectBestDefender(player.team, ball, players);
        if (closestOwn == player.playerId) {
            const Vec2 chaseTarget = (ball.vel.XY().Length() > 4.0f)
                ? (ball.pos.XY() + ball.vel.XY() * 0.35f)
                : ball.predictedLandingPos.XY();
            const Vec2 toBall = chaseTarget - player.pos.XY();
            const float d = toBall.Length();
            player.aiTargetPos = chaseTarget;
            if (d > 0.25f) {
                const Vec2 dir = toBall / d;
                in.moveX = dir.x;
                in.moveY = dir.y;
                in.sprintValue = (d > 2.5f) ? 1.0f : 0.45f;
            }
            return in;
        }
    }

    // =========================================================================
    // CASE 3: TEAM HAS BALL -> Off-Ball Attacking Runs & Passing Triangles
    // =========================================================================
    if (ownTeamHasBall) {
        Vec2 target = ownAnchor;
        const PlayerRuntimeState& carrier = players[ball.ownerPlayerId];
        const float distToCarrier = Vec2::Distance(player.pos.XY(), carrier.pos.XY());

        // Goal Poachers / Prolific Wingers / Hole Players make piercing off-ball runs behind the defensive line!
        const bool isRunner = (player.profile.archetype == PlayerArchetype::GoalPoacher ||
                               player.profile.archetype == PlayerArchetype::ProlificWinger ||
                               player.profile.archetype == PlayerArchetype::HolePlayer);
        if (isRunner && distToCarrier > 6.0f && distToCarrier < 42.0f) {
            // Stay JUST onside (either behind 2nd-last defender OR behind ball line when carrier is past line!)
            const float onsideLimitX = oppTactics.offsideLineX - attackDirX * 0.85f;
            const float ballOnsideX = ball.pos.x - attackDirX * 0.6f;
            float runX = target.x + attackDirX * ((ownTactics.playstyle == TeamPlaystyle::QuickCounter) ? 14.0f : 10.0f);
            if (attackDirX > 0.0f) {
                runX = std::min(runX, std::max(onsideLimitX, ballOnsideX));
            } else {
                runX = std::max(runX, std::min(onsideLimitX, ballOnsideX));
            }
            target.x = ClampVal(runX, -cfg.HalfLength() + 3.0f, cfg.HalfLength() - 3.0f);
            // Cut diagonally inward toward box when attacking deep in final third
            if (std::fabs(oppGoalX - target.x) < 20.0f) {
                target.y *= 0.65f;
            }
        } else if (ownTactics.playstyle == TeamPlaystyle::Possession && distToCarrier < 24.0f && distToCarrier > 10.0f) {
            target = Vec2::Lerp(target, carrier.pos.XY() + Vec2{attackDirX * 8.0f, (player.pos.y >= carrier.pos.y ? 8.5f : -8.5f)}, 0.45f);
        }

        // Prevent clumping onto the ball carrier
        const Vec2 fromCarrier = target - carrier.pos.XY();
        if (fromCarrier.Length() < 5.5f) {
            const Vec2 push = (fromCarrier.LengthSq() > kEpsilon) ? fromCarrier.Normalized() : Vec2{attackDirX, 0.5f}.Normalized();
            target = carrier.pos.XY() + push * 6.5f;
        }
        target.x = ClampVal(target.x, -cfg.HalfLength() + 2.5f, cfg.HalfLength() - 2.5f);
        target.y = ClampVal(target.y, -cfg.HalfWidth() + 2.0f, cfg.HalfWidth() - 2.0f);

        player.aiTargetPos = target;
        const Vec2 toT = target - player.pos.XY();
        const float d = toT.Length();
        if (d > 0.8f) {
            const Vec2 dir = toT / d;
            in.moveX = dir.x;
            in.moveY = dir.y;
            in.sprintValue = (d > 8.0f && isRunner && player.stamina > 0.30f) ? 0.90f : (d > 4.0f ? 0.35f : 0.0f);
        }
        return in;
    }

    // =========================================================================
    // CASE 4: OPPONENT HAS BALL -> Pressing, 2nd-Man Press, Match-up & Zonal Cover
    // =========================================================================
    const PlayerRuntimeState& oppCarrier = players[ball.ownerPlayerId];
    const int primaryPresserId = SelectBestDefender(player.team, ball, players);
    const bool isPrimaryPresser = (primaryPresserId == player.playerId) || player.isSecondManPress;
    const bool highPressActive = (ownTactics.playstyle == TeamPlaystyle::HighPress);

    if (isPrimaryPresser) {
        // Close down carrier from goal-side while using Match-up jockey in the intercept zone!
        const Vec2 ownGoalPos{-attackDirX * cfg.HalfLength(), 0.0f};
        const Vec2 goalSideOffset = (ownGoalPos - oppCarrier.pos.XY()).Normalized() * 1.15f;
        const Vec2 pressTarget = oppCarrier.pos.XY() + goalSideOffset;
        player.aiTargetPos = pressTarget;

        const Vec2 toTarget = pressTarget - player.pos.XY();
        const float distToCarrier = Vec2::Distance(player.pos.XY(), oppCarrier.pos.XY());
        const float d = toTarget.Length();
        if (d > 0.25f) {
            const Vec2 dir = toTarget / d;
            in.moveX = dir.x;
            in.moveY = dir.y;
        }

        if (distToCarrier < 4.2f && distToCarrier > 1.35f && diffSkill >= 0.75f) {
            // Authentic eFootball Match-up jockeying to cut passing lanes!
            in.matchUpShieldHeld = true;
        } else {
            in.sprintValue = (distToCarrier > 3.2f && (highPressActive || player.isSecondManPress)) ? 0.95f : 0.55f;
        }

        if (distToCarrier < 1.35f) {
            outWantsPress = true;
        }
        // Occasional clean slide tackle from side/front on Superstar when ball is exposed
        if (difficulty == AIDifficulty::Superstar && distToCarrier > 1.6f && distToCarrier < 2.5f &&
            oppCarrier.isSprinting && rng.NextUnit() < 0.012f) {
            outWantsSlide = true;
        }
        return in;
    }

    // Non-pressing teammates maintain zonal block, cover passing lanes, or trigger secondary press in HighPress
    Vec2 coverTarget = ownAnchor;
    if (highPressActive && Vec2::Distance(player.pos.XY(), oppCarrier.pos.XY()) < 14.0f) {
        // Ball-side overload compression!
        coverTarget = Vec2::Lerp(coverTarget, oppCarrier.pos.XY(), 0.34f);
    }

    // Defenders never drop absurdly behind their own goal line or break back-four compactness
    player.aiTargetPos = coverTarget;
    const Vec2 toCov = coverTarget - player.pos.XY();
    const float dCov = toCov.Length();
    if (dCov > 0.7f) {
        const Vec2 dir = toCov / dCov;
        in.moveX = dir.x;
        in.moveY = dir.y;
        in.sprintValue = (dCov > 9.0f) ? 0.85f : 0.0f;
    } else if (Vec2::Distance(player.pos.XY(), ball.pos.XY()) < 16.0f) {
        // Face the ball ready to cut passing lanes with Match-up
        in.matchUpShieldHeld = (diffSkill >= 0.80f);
    }
    return in;
}

}  // namespace lainfun
