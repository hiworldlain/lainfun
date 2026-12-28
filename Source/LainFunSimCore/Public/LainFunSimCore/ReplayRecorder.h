#pragma once

#include "LainFunSimCore/BallPhysics.h"
#include "LainFunSimCore/MatchRules.h"
#include "LainFunSimCore/PassAndShot.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/SimCoreExport.h"
#include "LainFunSimCore/TacticalAI.h"

#include <array>
#include <string>
#include <vector>

namespace lainfun {

struct LAINFUNSIMCORE_API TeamMatchStats {
    int goals = 0;
    int shots = 0;
    int shotsOnTarget = 0;
    int closeRangeShots = 0;
    int closeRangeGoals = 0;
    int passesAttempted = 0;
    int passesCompleted = 0;
    int matchUpInterceptions = 0;
    int tacklesWon = 0;
    int foulsCommitted = 0;
    int yellowCards = 0;
    int redCards = 0;
    int offsides = 0;
    int corners = 0;
    int gkSaves = 0;
    int gkRebounds = 0;
    int dynamicVolleys = 0;
    int stunningKicks = 0;
    float possessionTicks = 0.0f;
    double avgDefLineXSum = 0.0;
    int avgDefLineSamples = 0;
};

struct LAINFUNSIMCORE_API MatchStats {
    TeamMatchStats home;
    TeamMatchStats away;
    int totalFrames = 0;
    int restartCount = 0;
    int nanCount = 0;

    float HomePossessionPct() const {
        const float tot = home.possessionTicks + away.possessionTicks;
        return (tot > 0.0f) ? (100.0f * home.possessionTicks / tot) : 50.0f;
    }
    float AwayPossessionPct() const { return 100.0f - HomePossessionPct(); }
};

struct LAINFUNSIMCORE_API ReplayPlayerFrame {
    float x = 0.0f;
    float y = 0.0f;
    float yaw = 0.0f;
    float stamina = 1.0f;
    float chargePower = 0.0f;
    float anchorX = 0.0f;
    float anchorY = 0.0f;
    float targetX = 0.0f;
    float targetY = 0.0f;
    uint8_t flags = 0;  // bit0:hasBall, bit1:matchUp, bit2:shield, bit3:stunning, bit4:2ndPress, bit5:redCard, bit6:sprint
};

struct LAINFUNSIMCORE_API ReplayFrame {
    float timeSec = 0.0f;
    float displayMin = 0.0f;
    uint8_t phase = 0;
    int homeScore = 0;
    int awayScore = 0;
    float homeOffsideLineX = 0.0f;
    float awayOffsideLineX = 0.0f;
    Vec3 ballPos;
    Vec3 ballVel;
    Vec3 ballSpin;
    Vec3 ballLanding;
    int ballOwnerId = -1;
    PA2TargetResult pa2Overlay;
    std::array<ReplayPlayerFrame, 22> players;
};

class LAINFUNSIMCORE_API ReplayRecorder {
public:
    void Clear();
    void SetMetadata(const TeamProfile& homeTeam, const TeamProfile& awayTeam,
                     FormationId homeForm, TeamPlaystyle homeStyle,
                     FormationId awayForm, TeamPlaystyle awayStyle,
                     float pitchLength, float pitchWidth);

    void CaptureFrame(float simTimeSec,
                      const MatchRuleState& rules,
                      const BallState& ball,
                      const std::array<PlayerRuntimeState, 22>& players,
                      const TeamTacticalState& homeTac,
                      const TeamTacticalState& awayTac,
                      const PA2TargetResult& pa2Overlay);

    bool SaveToJsonFile(const std::string& filePath, const MatchStats& stats, int stride = 1) const;
    size_t FrameCount() const { return frames_.size(); }

private:
    TeamProfile homeTeam_;
    TeamProfile awayTeam_;
    FormationId homeForm_ = FormationId::F433;
    TeamPlaystyle homeStyle_ = TeamPlaystyle::Possession;
    FormationId awayForm_ = FormationId::F4231;
    TeamPlaystyle awayStyle_ = TeamPlaystyle::HighPress;
    float pitchLength_ = 105.0f;
    float pitchWidth_ = 68.0f;
    std::vector<ReplayFrame> frames_;
};

}  // namespace lainfun
