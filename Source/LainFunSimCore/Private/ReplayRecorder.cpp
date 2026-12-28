#include "LainFunSimCore/ReplayRecorder.h"

#include <cstdio>
#include <fstream>
#include <iomanip>

namespace lainfun {

void ReplayRecorder::Clear() {
    frames_.clear();
}

void ReplayRecorder::SetMetadata(const TeamProfile& homeTeam, const TeamProfile& awayTeam,
                                 FormationId homeForm, TeamPlaystyle homeStyle,
                                 FormationId awayForm, TeamPlaystyle awayStyle,
                                 float pitchLength, float pitchWidth) {
    homeTeam_ = homeTeam;
    awayTeam_ = awayTeam;
    homeForm_ = homeForm;
    homeStyle_ = homeStyle;
    awayForm_ = awayForm;
    awayStyle_ = awayStyle;
    pitchLength_ = pitchLength;
    pitchWidth_ = pitchWidth;
}

void ReplayRecorder::CaptureFrame(float simTimeSec,
                                  const MatchRuleState& rules,
                                  const BallState& ball,
                                  const std::array<PlayerRuntimeState, 22>& players,
                                  const TeamTacticalState& homeTac,
                                  const TeamTacticalState& awayTac,
                                  const PA2TargetResult& pa2Overlay) {
    ReplayFrame f;
    f.timeSec = simTimeSec;
    f.displayMin = rules.DisplayMatchMinute();
    f.phase = static_cast<uint8_t>(rules.phase);
    f.homeScore = rules.homeScore;
    f.awayScore = rules.awayScore;
    f.homeOffsideLineX = homeTac.offsideLineX;
    f.awayOffsideLineX = awayTac.offsideLineX;
    f.ballPos = ball.pos;
    f.ballVel = ball.vel;
    f.ballSpin = ball.spin;
    f.ballLanding = ball.predictedLandingPos;
    f.ballOwnerId = ball.ownerPlayerId;
    f.pa2Overlay = pa2Overlay;

    for (int i = 0; i < 22; ++i) {
        const auto& p = players[i];
        auto& rp = f.players[i];
        rp.x = p.pos.x;
        rp.y = p.pos.y;
        rp.yaw = p.facingYaw;
        rp.stamina = p.stamina;
        rp.chargePower = p.chargePower;
        rp.anchorX = p.formationAnchor.x;
        rp.anchorY = p.formationAnchor.y;
        rp.targetX = p.aiTargetPos.x;
        rp.targetY = p.aiTargetPos.y;
        rp.flags = 0;
        if (p.hasBall) rp.flags |= (1u << 0);
        if (p.isMatchUp) rp.flags |= (1u << 1);
        if (p.isShielding) rp.flags |= (1u << 2);
        if (p.chargeIsStunning) rp.flags |= (1u << 3);
        if (p.isSecondManPress) rp.flags |= (1u << 4);
        if (p.redCarded) rp.flags |= (1u << 5);
        if (p.isSprinting) rp.flags |= (1u << 6);
    }

    frames_.push_back(f);
}

namespace {

std::string EscapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

void WriteTeamMeta(std::ofstream& ofs, const TeamProfile& t, FormationId form, TeamPlaystyle style) {
    ofs << "{\"name\":\"" << EscapeJson(t.name) << "\",\"short\":\"" << EscapeJson(t.shortName)
        << "\",\"formation\":\"" << FormationToString(form)
        << "\",\"style\":\"" << PlaystyleToString(style)
        << "\",\"color\":[" << t.primaryColor[0] << "," << t.primaryColor[1] << "," << t.primaryColor[2]
        << "],\"players\":[";
    for (size_t i = 0; i < 11 && i < t.players.size(); ++i) {
        if (i > 0) ofs << ",";
        ofs << "{\"num\":" << t.players[i].number
            << ",\"name\":\"" << EscapeJson(t.players[i].name)
            << "\",\"role\":\"" << RoleToString(t.players[i].role) << "\"}";
    }
    ofs << "]}";
}

void WriteTeamStats(std::ofstream& ofs, const TeamMatchStats& s, float possPct) {
    ofs << "{\"goals\":" << s.goals
        << ",\"shots\":" << s.shots
        << ",\"shotsOnTarget\":" << s.shotsOnTarget
        << ",\"closeRangeShots\":" << s.closeRangeShots
        << ",\"closeRangeGoals\":" << s.closeRangeGoals
        << ",\"passesAttempted\":" << s.passesAttempted
        << ",\"passesCompleted\":" << s.passesCompleted
        << ",\"matchUpInterceptions\":" << s.matchUpInterceptions
        << ",\"tacklesWon\":" << s.tacklesWon
        << ",\"fouls\":" << s.foulsCommitted
        << ",\"yellows\":" << s.yellowCards
        << ",\"reds\":" << s.redCards
        << ",\"offsides\":" << s.offsides
        << ",\"gkSaves\":" << s.gkSaves
        << ",\"gkRebounds\":" << s.gkRebounds
        << ",\"dynamicVolleys\":" << s.dynamicVolleys
        << ",\"stunningKicks\":" << s.stunningKicks
        << ",\"possessionPct\":" << possPct << "}";
}

}  // namespace

bool ReplayRecorder::SaveToJsonFile(const std::string& filePath, const MatchStats& stats, int stride) const {
    std::ofstream ofs(filePath, std::ios::out | std::ios::trunc);
    if (!ofs.is_open()) return false;

    const int step = std::max(1, stride);
    ofs << std::fixed << std::setprecision(2);
    ofs << "{\n  \"meta\": {\"pitchLength\":" << pitchLength_ << ",\"pitchWidth\":" << pitchWidth_
        << ",\"fps\":" << (60.0f / static_cast<float>(step)) << ",\"home\":";
    WriteTeamMeta(ofs, homeTeam_, homeForm_, homeStyle_);
    ofs << ",\"away\":";
    WriteTeamMeta(ofs, awayTeam_, awayForm_, awayStyle_);
    ofs << "},\n  \"stats\": {\"home\":";
    WriteTeamStats(ofs, stats.home, stats.HomePossessionPct());
    ofs << ",\"away\":";
    WriteTeamStats(ofs, stats.away, stats.AwayPossessionPct());
    ofs << "},\n  \"frames\": [\n";

    bool firstFrame = true;
    for (size_t idx = 0; idx < frames_.size(); idx += static_cast<size_t>(step)) {
        const auto& f = frames_[idx];
        if (!firstFrame) ofs << ",\n";
        firstFrame = false;

        ofs << "    {\"t\":" << f.timeSec
            << ",\"m\":" << f.displayMin
            << ",\"ph\":" << static_cast<int>(f.phase)
            << ",\"hs\":" << f.homeScore
            << ",\"as\":" << f.awayScore
            << ",\"hol\":" << f.homeOffsideLineX
            << ",\"aol\":" << f.awayOffsideLineX
            << ",\"b\":[" << f.ballPos.x << "," << f.ballPos.y << "," << f.ballPos.z
            << "," << f.ballVel.x << "," << f.ballVel.y << "," << f.ballVel.z
            << "," << f.ballSpin.z << "," << f.ballLanding.x << "," << f.ballLanding.y << "]"
            << ",\"bo\":" << f.ballOwnerId;

        if (f.pa2Overlay.valid) {
            ofs << ",\"pa\":[" << f.pa2Overlay.aimOrigin.x << "," << f.pa2Overlay.aimOrigin.y
                << "," << f.pa2Overlay.rawAimDir.x << "," << f.pa2Overlay.rawAimDir.y
                << "," << f.pa2Overlay.targetPoint.x << "," << f.pa2Overlay.targetPoint.y
                << "," << f.pa2Overlay.coneHalfAngleDeg << "]";
        }

        ofs << ",\"p\":[";
        for (int i = 0; i < 22; ++i) {
            const auto& rp = f.players[i];
            if (i > 0) ofs << ",";
            ofs << "[" << rp.x << "," << rp.y << "," << rp.yaw << "," << rp.stamina
                << "," << rp.chargePower << "," << static_cast<int>(rp.flags)
                << "," << rp.anchorX << "," << rp.anchorY
                << "," << rp.targetX << "," << rp.targetY << "]";
        }
        ofs << "]}";
    }
    ofs << "\n  ]\n}\n";
    return true;
}

}  // namespace lainfun
