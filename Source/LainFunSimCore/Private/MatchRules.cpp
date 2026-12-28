#include "LainFunSimCore/MatchRules.h"

#include <algorithm>
#include <cmath>

namespace lainfun {

const char* MatchPhaseToString(MatchPhase phase) {
    switch (phase) {
        case MatchPhase::KickOff: return "KickOff";
        case MatchPhase::InPlay: return "InPlay";
        case MatchPhase::GoalCelebration: return "GoalCelebration";
        case MatchPhase::ThrowIn: return "ThrowIn";
        case MatchPhase::CornerKick: return "CornerKick";
        case MatchPhase::GoalKick: return "GoalKick";
        case MatchPhase::FreeKick: return "FreeKick";
        case MatchPhase::PenaltyKick: return "PenaltyKick";
        case MatchPhase::HalfTime: return "HalfTime";
        case MatchPhase::FullTime: return "FullTime";
    }
    return "InPlay";
}

float MatchRuleState::DisplayMatchMinute() const {
    const float baseMin = (halfNumber == 1) ? 0.0f : 45.0f;
    const float ratio = halfElapsedRealSec / std::max(halfDurationRealSec, 1.0f);
    return baseMin + ratio * 45.0f;
}

void MatchRules::CaptureOffsideSnapshot(MatchRuleState& rules,
                                        const PlayerRuntimeState& passer,
                                        const BallState& ball,
                                        const std::array<PlayerRuntimeState, 22>& players,
                                        const PhysicsConfig& cfg,
                                        bool isExemptRestart) {
    rules.offside.flaggedPlayers.fill(false);
    if (isExemptRestart) {
        rules.offside.active = false;
        return;
    }

    const TeamSide attTeam = passer.team;
    const TeamSide defTeam = OppositeSide(attTeam);
    const float attDir = rules.AttackDirX(attTeam);
    const float defDir = rules.AttackDirX(defTeam);
    const float offsideLineX = TacticalAI::ComputeOffsideLineX(defTeam, defDir, players, cfg);

    bool anyFlagged = false;
    for (const auto& p : players) {
        if (!p.IsActiveOnPitch() || p.team != attTeam || p.playerId == passer.playerId) continue;

        // Offside requires ALL 3 conditions (IFAB Law 11):
        // 1) In opponent's half
        const bool inOppHalf = (p.pos.x * attDir > 0.05f);
        // 2) Strictly ahead of the ball
        const bool aheadOfBall = (p.pos.x * attDir > ball.pos.x * attDir + 0.12f);
        // 3) Strictly ahead of the 2nd-last opponent
        const bool aheadOfSecondLast = (p.pos.x * attDir > offsideLineX * attDir + 0.15f);

        if (inOppHalf && aheadOfBall && aheadOfSecondLast) {
            rules.offside.flaggedPlayers[p.playerId] = true;
            anyFlagged = true;
        }
    }

    rules.offside.active = anyFlagged;
    rules.offside.kickingTeam = attTeam;
    rules.offside.kickSequenceId = ball.kickSequenceId;
}

bool MatchRules::CheckOffsideInfringement(const MatchRuleState& rules,
                                          const PlayerRuntimeState& toucher,
                                          const BallState& ball) {
    if (!rules.offside.active) return false;
    if (ball.kickSequenceId != rules.offside.kickSequenceId) return false;
    if (toucher.team != rules.offside.kickingTeam) return false;
    return rules.offside.flaggedPlayers[toucher.playerId];
}

namespace {

int PickRestartTaker(TeamSide team, const Vec2& spot, bool preferGoalkeeper,
                     const std::array<PlayerRuntimeState, 22>& players) {
    const int baseIdx = (team == TeamSide::Home) ? 0 : 11;
    if (preferGoalkeeper && players[baseIdx].IsActiveOnPitch()) {
        return baseIdx;
    }
    int bestId = -1;
    float bestDist = 1e9f;
    for (int i = 1; i < 11; ++i) {
        const auto& p = players[baseIdx + i];
        if (!p.IsActiveOnPitch()) continue;
        const float d = Vec2::Distance(p.pos.XY(), spot);
        if (d < bestDist) {
            bestDist = d;
            bestId = p.playerId;
        }
    }
    return (bestId >= 0) ? bestId : baseIdx;
}

}  // namespace

void MatchRules::ArrangePlayersForRestart(MatchRuleState& rules,
                                          std::array<PlayerRuntimeState, 22>& players,
                                          BallState& ball,
                                          const TeamTacticalState& homeTactics,
                                          const TeamTacticalState& awayTactics,
                                          const PhysicsConfig& cfg) {
    // Clear dynamic states across all players
    for (auto& p : players) {
        p.vel = {0.0f, 0.0f, 0.0f};
        p.hasBall = false;
        p.imbalanceTimer = 0.0f;
        p.slideTackleTimer = 0.0f;
        p.firstTouchLockTimer = 0.0f;
        p.dribbleTouchCooldown = 0.0f;
        p.kickLockTimer = 0.0f;
        p.chargeType = ActionChargeType::None;
        p.chargePower = 0.0f;
        p.chargeTime = 0.0f;
        p.isMatchUp = false;
        p.isShielding = false;
        p.isSecondManPress = false;
        p.gkTrackingShot = false;
        p.gkIsRushing = false;
    }

    ball.ownerPlayerId = -1;
    ball.vel = {0.0f, 0.0f, 0.0f};
    ball.spin = {0.0f, 0.0f, 0.0f};
    ball.isShotInFlight = false;
    ball.hitWoodwork = false;
    ball.timeSinceKick = 0.0f;
    rules.offside.active = false;
    rules.offside.flaggedPlayers.fill(false);

    const float halfL = cfg.HalfLength();
    const float halfW = cfg.HalfWidth();

    // Clamp restart spot safely
    Vec2 spot = rules.restartSpot;
    if (rules.phase == MatchPhase::KickOff) {
        spot = {0.0f, 0.0f};
    } else if (rules.phase == MatchPhase::PenaltyKick) {
        const float attDir = rules.AttackDirX(rules.restartTeam);
        spot = {attDir * (halfL - 11.0f), 0.0f};
    } else if (rules.phase == MatchPhase::GoalKick) {
        const float attDir = rules.AttackDirX(rules.restartTeam);
        spot = {-attDir * (halfL - 5.5f), (spot.y >= 0.0f ? 4.5f : -4.5f)};
    } else if (rules.phase == MatchPhase::CornerKick) {
        const float attDir = rules.AttackDirX(rules.restartTeam);
        spot = {attDir * (halfL - 0.5f), (spot.y >= 0.0f ? halfW - 0.5f : -halfW + 0.5f)};
    } else if (rules.phase == MatchPhase::ThrowIn) {
        spot.x = ClampVal(spot.x, -halfL + 1.5f, halfL - 1.5f);
        spot.y = (spot.y >= 0.0f) ? (halfW - 0.35f) : (-halfW + 0.35f);
    } else {
        spot.x = ClampVal(spot.x, -halfL + 2.0f, halfL - 2.0f);
        spot.y = ClampVal(spot.y, -halfW + 2.0f, halfW - 2.0f);
    }

    rules.restartSpot = spot;
    ball.pos = Vec3{spot, cfg.ballRadius};
    ball.predictedLandingPos = ball.pos;

    // Place all 22 players into clean formation anchors first
    for (auto& p : players) {
        if (!p.IsActiveOnPitch()) {
            p.pos = {0.0f, halfW + 8.0f, 0.0f};
            continue;
        }
        const auto& tac = (p.team == TeamSide::Home) ? homeTactics : awayTactics;
        const float attDir = rules.AttackDirX(p.team);
        Vec2 anchor = TacticalAI::ComputeFormationAnchor(
            tac.formation, tac.playstyle, p.slotIndex, attDir,
            p.team == rules.restartTeam, spot, 0.0f, 0.0f, cfg);

        if (rules.phase == MatchPhase::KickOff) {
            // Strictly enforce each team stays inside own half during KickOff!
            if (p.slotIndex > 0) {
                anchor.x = (attDir > 0.0f) ? std::min(anchor.x, -2.5f) : std::max(anchor.x, 2.5f);
                if (p.team != rules.restartTeam && anchor.Length() < 9.5f) {
                    anchor = anchor.Normalized() * 10.2f;
                }
            }
        } else if (rules.phase == MatchPhase::PenaltyKick) {
            const float attPenDir = rules.AttackDirX(rules.restartTeam);
            if (p.IsGoalkeeper() && p.team != rules.restartTeam) {
                anchor = {attPenDir * (halfL - 0.35f), 0.0f};
            } else if (!p.IsGoalkeeper()) {
                // Everyone outside penalty box behind the penalty arc!
                const float boxEdgeX = attPenDir * (halfL - cfg.penaltyAreaLength - 1.8f);
                anchor.x = (attPenDir > 0.0f) ? std::min(anchor.x, boxEdgeX) : std::max(anchor.x, boxEdgeX);
                if (std::fabs(anchor.y) < 3.5f) {
                    anchor.y = (p.slotIndex % 2 == 0) ? 5.5f + p.slotIndex * 0.6f : -(5.5f + p.slotIndex * 0.6f);
                }
            }
        } else {
            // Ensure defending opponents respect 9.15m distance from restart spot
            if (p.team != rules.restartTeam && !p.IsGoalkeeper()) {
                const float d = Vec2::Distance(anchor, spot);
                if (d < 9.5f) {
                    const Vec2 away = (d > kEpsilon) ? (anchor - spot) / d : Vec2{-rules.AttackDirX(rules.restartTeam), 0.2f}.Normalized();
                    anchor = spot + away * 9.8f;
                    anchor.x = ClampVal(anchor.x, -halfL + 2.0f, halfL - 2.0f);
                    anchor.y = ClampVal(anchor.y, -halfW + 2.0f, halfW - 2.0f);
                }
            }
        }

        p.pos = Vec3{anchor, 0.0f};
        p.formationAnchor = anchor;
        p.aiTargetPos = anchor;
        p.facingYaw = YawFromDir(spot - anchor);
    }

    // Place a 3-man wall for direct free kicks within 30m of opponent goal
    if (rules.phase == MatchPhase::FreeKick) {
        const float attDir = rules.AttackDirX(rules.restartTeam);
        const Vec2 goalPos{attDir * halfL, 0.0f};
        const float distGoal = Vec2::Distance(spot, goalPos);
        if (distGoal < 30.0f && distGoal > 12.0f) {
            const Vec2 toGoal = (goalPos - spot) / distGoal;
            const Vec2 perp{-toGoal.y, toGoal.x};
            const TeamSide defTeam = OppositeSide(rules.restartTeam);
            int wallCount = 0;
            for (auto& p : players) {
                if (!p.IsActiveOnPitch() || p.team != defTeam || p.IsGoalkeeper()) continue;
                if (p.slotIndex >= 5 && p.slotIndex <= 7 && wallCount < 3) {
                    const float lateral = (wallCount - 1) * 0.72f;
                    const Vec2 wallPos = spot + toGoal * 9.35f + perp * lateral;
                    p.pos = Vec3{wallPos, 0.0f};
                    p.facingYaw = YawFromDir(spot - wallPos);
                    ++wallCount;
                }
            }
        }
    }

    // Position the designated restart taker right at the ball
    const bool useGk = (rules.phase == MatchPhase::GoalKick);
    int takerId = -1;
    if (rules.phase == MatchPhase::KickOff || rules.phase == MatchPhase::PenaltyKick) {
        const int base = (rules.restartTeam == TeamSide::Home) ? 0 : 11;
        takerId = players[base + 9].IsActiveOnPitch() ? (base + 9) : PickRestartTaker(rules.restartTeam, spot, false, players);
    } else {
        takerId = PickRestartTaker(rules.restartTeam, spot, useGk, players);
    }
    rules.restartTakerId = takerId;

    auto& taker = players[takerId];
    const float attDir = rules.AttackDirX(rules.restartTeam);
    const Vec2 approachOffset = (rules.phase == MatchPhase::ThrowIn)
        ? Vec2{0.0f, (spot.y >= 0.0f ? 0.45f : -0.45f)}
        : Vec2{-attDir * 0.75f, 0.0f};
    taker.pos = Vec3{spot + approachOffset, 0.0f};
    taker.facingYaw = YawFromDir(Vec2{attDir, 0.0f});
    taker.hasBall = true;
    ball.ownerPlayerId = taker.playerId;
    ball.lastTouchPlayerId = taker.playerId;
    ball.lastTouchTeam = taker.team;
}

void MatchRules::ResolveOutOfBounds(MatchRuleState& rules,
                                    const Vec3& exitPoint,
                                    const BallState& ball,
                                    const PhysicsConfig& cfg) {
    const float halfL = cfg.HalfLength();
    const float halfW = cfg.HalfWidth();

    // Touchline -> Throw-in
    if (std::fabs(exitPoint.y) >= halfW - 0.35f && std::fabs(exitPoint.x) < halfL) {
        rules.phase = MatchPhase::ThrowIn;
        rules.restartTeam = OppositeSide(ball.lastTouchTeam);
        rules.restartSpot = {ClampVal(exitPoint.x, -halfL + 1.5f, halfL - 1.5f),
                             (exitPoint.y >= 0.0f ? halfW - 0.35f : -halfW + 0.35f)};
        rules.phaseTimer = 0.0f;
        rules.lastBannerText = "THROW IN";
        rules.bannerTimer = 1.6f;
        return;
    }

    // Endline (by-line) -> Corner kick OR Goal kick depending on which team touched it last
    const bool leftEnd = (exitPoint.x < 0.0f);
    // Which team defends the left end (-halfL)? The team with AttackDirX > 0!
    const TeamSide defendingEndTeam = leftEnd
        ? ((rules.HomeAttackDirX() > 0.0f) ? TeamSide::Home : TeamSide::Away)
        : ((rules.HomeAttackDirX() < 0.0f) ? TeamSide::Home : TeamSide::Away);

    if (ball.lastTouchTeam == defendingEndTeam) {
        // Defender knocked it behind own goal line -> Corner Kick for attacker!
        rules.phase = MatchPhase::CornerKick;
        rules.restartTeam = OppositeSide(defendingEndTeam);
        rules.restartSpot = {leftEnd ? (-halfL + 0.5f) : (halfL - 0.5f),
                             (exitPoint.y >= 0.0f ? halfW - 0.5f : -halfW + 0.5f)};
        rules.lastBannerText = "CORNER KICK";
    } else {
        // Attacker sent it wide -> Goal Kick for defender!
        rules.phase = MatchPhase::GoalKick;
        rules.restartTeam = defendingEndTeam;
        rules.restartSpot = {leftEnd ? (-halfL + 5.5f) : (halfL - 5.5f),
                             (exitPoint.y >= 0.0f ? 4.5f : -4.5f)};
        rules.lastBannerText = "GOAL KICK";
    }
    rules.phaseTimer = 0.0f;
    rules.bannerTimer = 1.6f;
}

void MatchRules::AwardGoal(MatchRuleState& rules, TeamSide scoringTeam, const std::string& scorerName) {
    if (scoringTeam == TeamSide::Home) {
        ++rules.homeScore;
    } else {
        ++rules.awayScore;
    }
    rules.phase = MatchPhase::GoalCelebration;
    rules.restartTeam = OppositeSide(scoringTeam);
    rules.restartSpot = {0.0f, 0.0f};
    rules.phaseTimer = 0.0f;
    rules.lastBannerText = "GOAL! " + scorerName;
    rules.bannerTimer = 2.8f;
}

void MatchRules::ApplyFoulAndCards(MatchRuleState& rules,
                                   std::array<PlayerRuntimeState, 22>& players,
                                   int defenderId,
                                   const Vec2& foulSpot,
                                   bool insidePenaltyBox,
                                   bool yellowCard,
                                   bool straightRed,
                                   const PhysicsConfig& cfg) {
    if (defenderId < 0 || defenderId >= 22) return;
    auto& offender = players[defenderId];
    std::string cardSuffix;
    if (straightRed) {
        offender.redCarded = true;
        cardSuffix = " (RED CARD)";
    } else if (yellowCard) {
        ++offender.yellowCards;
        if (offender.yellowCards >= 2) {
            offender.redCarded = true;
            cardSuffix = " (2ND YELLOW -> RED)";
        } else {
            cardSuffix = " (YELLOW CARD)";
        }
    }

    const TeamSide awardedTeam = OppositeSide(offender.team);
    rules.restartTeam = awardedTeam;
    rules.phaseTimer = 0.0f;

    if (insidePenaltyBox) {
        rules.phase = MatchPhase::PenaltyKick;
        rules.restartSpot = {rules.AttackDirX(awardedTeam) * (cfg.HalfLength() - 11.0f), 0.0f};
        rules.lastBannerText = "PENALTY!" + cardSuffix;
    } else {
        rules.phase = MatchPhase::FreeKick;
        rules.restartSpot = foulSpot;
        rules.lastBannerText = "FREE KICK" + cardSuffix;
    }
    rules.bannerTimer = 2.2f;
}

}  // namespace lainfun
