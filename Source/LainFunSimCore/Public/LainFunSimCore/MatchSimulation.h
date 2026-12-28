#pragma once

#include "LainFunSimCore/BallPhysics.h"
#include "LainFunSimCore/GoalkeeperAI.h"
#include "LainFunSimCore/InputState.h"
#include "LainFunSimCore/MatchRules.h"
#include "LainFunSimCore/PassAndShot.h"
#include "LainFunSimCore/PhysicalDefense.h"
#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerKinematics.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/ReplayRecorder.h"
#include "LainFunSimCore/SimCoreExport.h"
#include "LainFunSimCore/TacticalAI.h"

#include <array>
#include <cstdint>
#include <vector>

namespace lainfun {

struct LAINFUNSIMCORE_API MatchSetupConfig {
    MatchControlMode controlMode = MatchControlMode::PlayerVsAI;
    AIDifficulty aiDifficulty = AIDifficulty::Standard;
    TeamProfile homeTeam;
    TeamProfile awayTeam;
    FormationId homeFormation = FormationId::F433;
    TeamPlaystyle homePlaystyle = TeamPlaystyle::Possession;
    FormationId awayFormation = FormationId::F4231;
    TeamPlaystyle awayPlaystyle = TeamPlaystyle::HighPress;
    float halfDurationRealSec = 300.0f;  // Default 5 min real half -> 45'
    uint64_t randomSeed = 20270001ULL;
    bool recordReplay = false;
};

class LAINFUNSIMCORE_API MatchSimulation {
public:
    static constexpr float kControlDt = 1.0f / 60.0f;  // 60Hz AI, input & decision tick
    static constexpr int kPhysicsSubsteps = 2;          // 120Hz ball physics & collision sub-stepping

    explicit MatchSimulation(const PhysicsConfig& cfg = PhysicsConfig::MakeDefault());

    void StartMatch(const MatchSetupConfig& setup);

    // Advance exactly 1/60s deterministic simulation frame
    void StepFrame(const PlayerInputFrame& p1Input, const PlayerInputFrame& p2Input);

    // Live tactical adjustments (callable from UE5 Pause Menu mid-match)
    void SetTeamTactics(TeamSide team, FormationId formation, TeamPlaystyle playstyle);
    void TriggerOffsideTrap(TeamSide team);

    // Read-only state accessors for UE5 presentation layer & unit tests
    const PhysicsConfig& Config() const { return cfg_; }
    const MatchSetupConfig& Setup() const { return setup_; }
    const MatchRuleState& Rules() const { return rules_; }
    const BallState& Ball() const { return ball_; }
    const std::array<PlayerRuntimeState, 22>& Players() const { return players_; }
    const TeamTacticalState& HomeTactics() const { return homeTactics_; }
    const TeamTacticalState& AwayTactics() const { return awayTactics_; }
    const MatchStats& Stats() const { return stats_; }
    const PA2TargetResult& ActivePA2Overlay() const { return lastPA2Overlay_; }
    const std::vector<Vec3>& PredictedBallArc() const { return predictedArc_; }
    const ReplayRecorder& Recorder() const { return recorder_; }

    int HumanPlayerId(int controllerIndex) const {
        return (controllerIndex == 0) ? p1ControlledId_ : p2ControlledId_;
    }
    float SimTimeSec() const { return simTimeSec_; }
    bool IsFinished() const { return rules_.phase == MatchPhase::FullTime; }

    // Direct mutable state helpers strictly for deterministic scenario unit tests
    BallState& MutableBall() { return ball_; }
    std::array<PlayerRuntimeState, 22>& MutablePlayers() { return players_; }
    MatchRuleState& MutableRules() { return rules_; }

private:
    PhysicsConfig cfg_;
    MatchSetupConfig setup_;
    DeterministicRng rng_;

    MatchRuleState rules_;
    BallState ball_;
    std::array<PlayerRuntimeState, 22> players_;
    TeamTacticalState homeTactics_;
    TeamTacticalState awayTactics_;
    MatchStats stats_;
    ReplayRecorder recorder_;

    PA2TargetResult lastPA2Overlay_;
    std::vector<Vec3> predictedArc_;

    int p1ControlledId_ = 9;
    int p2ControlledId_ = 20;
    float simTimeSec_ = 0.0f;
    int lastPasserId_ = -1;
    TeamSide lastPasserTeam_ = TeamSide::Home;
    bool pendingPassCounted_ = false;
    bool lastShotWasCloseRange_ = false;
    TeamSide lastShotTeam_ = TeamSide::Home;
    float gkHoldTimer_[2] = {0.0f, 0.0f};
    TeamSide prevPossessionTeam_ = TeamSide::Home;

    void UpdateHumanCursorSelection(const PlayerInputFrame& p1Input, const PlayerInputFrame& p2Input);
    void HandleLooseBallPickup();
    void HandleRestartExecution(const PlayerInputFrame& p1Input, const PlayerInputFrame& p2Input);
    void HandleGoalkeeperDistribution(int gkIdx, float dt);
    void RecordKickTelemetry(const KickExecutionEvent& ev, TeamSide team);
    void CheckNaNSanity();
};

}  // namespace lainfun
