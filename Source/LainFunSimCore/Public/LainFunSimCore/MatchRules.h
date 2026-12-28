#pragma once

#include "LainFunSimCore/BallPhysics.h"
#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/SimCoreExport.h"
#include "LainFunSimCore/TacticalAI.h"

#include <array>
#include <cstdint>
#include <string>

namespace lainfun {

enum class MatchPhase : uint8_t {
    KickOff = 0,
    InPlay,
    GoalCelebration,
    ThrowIn,
    CornerKick,
    GoalKick,
    FreeKick,
    PenaltyKick,
    HalfTime,
    FullTime
};

LAINFUNSIMCORE_API const char* MatchPhaseToString(MatchPhase phase);

struct LAINFUNSIMCORE_API OffsideSnapshot {
    bool active = false;
    TeamSide kickingTeam = TeamSide::Home;
    int kickSequenceId = -1;
    std::array<bool, 22> flaggedPlayers{};
};

struct LAINFUNSIMCORE_API MatchRuleState {
    MatchPhase phase = MatchPhase::KickOff;
    int halfNumber = 1;                  // 1 or 2
    float halfDurationRealSec = 300.0f;  // Default 5 min real time -> 45' display
    float halfElapsedRealSec = 0.0f;
    float stoppageRealSec = 10.0f;       // ~1.5 display min stoppage
    float phaseTimer = 0.0f;

    int homeScore = 0;
    int awayScore = 0;

    TeamSide restartTeam = TeamSide::Home;
    int restartTakerId = 9;
    Vec2 restartSpot{0.0f, 0.0f};
    std::string lastBannerText = "KICK OFF";
    float bannerTimer = 2.0f;

    OffsideSnapshot offside;

    float HomeAttackDirX() const { return (halfNumber == 1) ? 1.0f : -1.0f; }
    float AwayAttackDirX() const { return -HomeAttackDirX(); }
    float AttackDirX(TeamSide team) const {
        return (team == TeamSide::Home) ? HomeAttackDirX() : AwayAttackDirX();
    }
    float DisplayMatchMinute() const;
};

class LAINFUNSIMCORE_API MatchRules {
public:
    // Record offside-positioned teammates at the exact moment a pass is struck
    static void CaptureOffsideSnapshot(MatchRuleState& rules,
                                       const PlayerRuntimeState& passer,
                                       const BallState& ball,
                                       const std::array<PlayerRuntimeState, 22>& players,
                                       const PhysicsConfig& cfg,
                                       bool isExemptRestart);

    // Check if touching the ball triggers an offside infringement
    static bool CheckOffsideInfringement(const MatchRuleState& rules,
                                         const PlayerRuntimeState& toucher,
                                         const BallState& ball);

    // Position all 22 players and ball cleanly for any restart phase
    static void ArrangePlayersForRestart(MatchRuleState& rules,
                                         std::array<PlayerRuntimeState, 22>& players,
                                         BallState& ball,
                                         const TeamTacticalState& homeTactics,
                                         const TeamTacticalState& awayTactics,
                                         const PhysicsConfig& cfg);

    // Determine ThrowIn / CornerKick / GoalKick when ball crosses pitch perimeter
    static void ResolveOutOfBounds(MatchRuleState& rules,
                                   const Vec3& exitPoint,
                                   const BallState& ball,
                                   const PhysicsConfig& cfg);

    // Award goal, update score & transition to GoalCelebration -> KickOff
    static void AwardGoal(MatchRuleState& rules, TeamSide scoringTeam, const std::string& scorerName);

    // Apply foul, yellow/red card discipline, and transition to FreeKick or PenaltyKick
    static void ApplyFoulAndCards(MatchRuleState& rules,
                                  std::array<PlayerRuntimeState, 22>& players,
                                  int defenderId,
                                  const Vec2& foulSpot,
                                  bool insidePenaltyBox,
                                  bool yellowCard,
                                  bool straightRed,
                                  const PhysicsConfig& cfg);
};

}  // namespace lainfun
