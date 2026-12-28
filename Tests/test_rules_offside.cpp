#include "LainFunSimCore/MatchRules.h"

#include <iostream>

using namespace lainfun;

#define REQUIRE(cond, msg)                                                                \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::cerr << "[FAIL] " << msg << " (line " << __LINE__ << ")\n";             \
            return 1;                                                                     \
        }                                                                                 \
    } while (0)

int main() {
    const PhysicsConfig cfg = PhysicsConfig::MakeDefault();
    MatchRuleState rules;
    rules.halfNumber = 1;  // Home attacks +X

    std::array<PlayerRuntimeState, 22> players{};
    for (int i = 0; i < 22; ++i) {
        players[i].playerId = i;
        players[i].team = (i < 11) ? TeamSide::Home : TeamSide::Away;
        players[i].slotIndex = i % 11;
        players[i].pos = {(i < 11) ? -10.0f : 10.0f, 0.0f, 0.0f};
    }

    // Away GK at +50m, 2nd-last Away defender at +25m -> offside line is +25m
    players[11].pos = {50.0f, 0.0f, 0.0f};
    players[12].pos = {25.0f, 2.0f, 0.0f};
    for (int i = 13; i < 22; ++i) players[i].pos = {15.0f, 0.0f, 0.0f};

    // Home passer at +10m
    players[6].pos = {10.0f, 0.0f, 0.0f};
    // Home striker #9 offside at +28m
    players[9].pos = {28.0f, 0.0f, 0.0f};
    // Home winger #10 onside at +23m
    players[10].pos = {23.0f, 10.0f, 0.0f};
    // Home defender #4 in own half at -5m
    players[4].pos = {-5.0f, 0.0f, 0.0f};

    BallState ball;
    ball.pos = {10.5f, 0.0f, cfg.ballRadius};
    ball.kickSequenceId = 7;

    // 1. Open play offside snapshot
    MatchRules::CaptureOffsideSnapshot(rules, players[6], ball, players, cfg, false);
    REQUIRE(MatchRules::CheckOffsideInfringement(rules, players[9], ball), "Striker ahead of 2nd-last defender & ball in opp half MUST be offside");
    REQUIRE(!MatchRules::CheckOffsideInfringement(rules, players[10], ball), "Winger behind 2nd-last defender MUST be onside");
    REQUIRE(!MatchRules::CheckOffsideInfringement(rules, players[4], ball), "Player in own half MUST never be offside");

    // 2. Corner/ThrowIn/GoalKick exemption
    MatchRules::CaptureOffsideSnapshot(rules, players[6], ball, players, cfg, true);
    REQUIRE(!MatchRules::CheckOffsideInfringement(rules, players[9], ball), "Exempt restarts (corner/throw-in/goal kick) must NOT flag offside");

    // 3. Out-of-bounds transitions: ThrowIn, CornerKick, GoalKick
    {
        ball.lastTouchTeam = TeamSide::Home;
        MatchRules::ResolveOutOfBounds(rules, {12.0f, cfg.HalfWidth() + 0.2f, 0.1f}, ball, cfg);
        REQUIRE(rules.phase == MatchPhase::ThrowIn && rules.restartTeam == TeamSide::Away, "Sideline exit must award ThrowIn to opponent");

        // Away knocks ball behind their own (+X) goal line -> Corner for Home!
        ball.lastTouchTeam = TeamSide::Away;
        MatchRules::ResolveOutOfBounds(rules, {cfg.HalfLength() + 0.2f, 12.0f, 0.1f}, ball, cfg);
        REQUIRE(rules.phase == MatchPhase::CornerKick && rules.restartTeam == TeamSide::Home, "Defender behind own line must award CornerKick");

        // Home sends shot wide behind Away's (+X) goal line -> GoalKick for Away!
        ball.lastTouchTeam = TeamSide::Home;
        MatchRules::ResolveOutOfBounds(rules, {cfg.HalfLength() + 0.2f, -12.0f, 0.1f}, ball, cfg);
        REQUIRE(rules.phase == MatchPhase::GoalKick && rules.restartTeam == TeamSide::Away, "Attacker wide behind line must award GoalKick");
    }

    // 4. Two yellow cards trigger Red Card dismissal
    {
        MatchRules::ApplyFoulAndCards(rules, players, 12, {20.0f, 5.0f}, false, true, false, cfg);
        REQUIRE(players[12].yellowCards == 1 && !players[12].redCarded, "First yellow must not send player off");
        MatchRules::ApplyFoulAndCards(rules, players, 12, {22.0f, 5.0f}, false, true, false, cfg);
        REQUIRE(players[12].redCarded, "Second yellow must send player off with red card");
    }

    std::cout << "[PASS] test_rules_offside\n";
    return 0;
}
