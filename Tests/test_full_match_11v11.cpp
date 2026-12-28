#include "LainFunSimCore/JsonConfigLoader.h"
#include "LainFunSimCore/MatchSimulation.h"

#include <cmath>
#include <iostream>
#include <string>

using namespace lainfun;

#define REQUIRE(cond, msg)                                                                \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::cerr << "[FAIL] " << msg << " (line " << __LINE__ << ")\n";             \
            return 1;                                                                     \
        }                                                                                 \
    } while (0)

int main(int argc, char** argv) {
    PhysicsConfig cfg = PhysicsConfig::MakeDefault();
    std::vector<TeamProfile> teams;
    if (argc > 1) {
        std::string err;
        REQUIRE(JsonConfigLoader::LoadPhysicsConfigFromFile(std::string(argv[1]) + "/physics_config.json", cfg, &err), err);
        REQUIRE(JsonConfigLoader::LoadTeamsFromFile(std::string(argv[1]) + "/teams.json", teams, &err), err);
    } else {
        teams = JsonConfigLoader::MakeBuiltInTeams();
    }
    REQUIRE(teams.size() >= 2, "Need at least 2 teams loaded");

    auto runFullMatch = [&](uint64_t seed) {
        MatchSimulation sim(cfg);
        MatchSetupConfig setup;
        setup.controlMode = MatchControlMode::AIvsAI;
        setup.aiDifficulty = AIDifficulty::Standard;
        setup.homeTeam = teams[0];
        setup.awayTeam = teams[1];
        setup.homeFormation = FormationId::F433;
        setup.homePlaystyle = TeamPlaystyle::Possession;
        setup.awayFormation = FormationId::F4231;
        setup.awayPlaystyle = TeamPlaystyle::HighPress;
        setup.halfDurationRealSec = 120.0f;  // Fast full 90' regression test (2 min real halves)
        setup.randomSeed = seed;
        setup.recordReplay = false;
        sim.StartMatch(setup);

        const PlayerInputFrame idle{};
        int guard = 0;
        while (!sim.IsFinished() && guard < 35000) {
            sim.StepFrame(idle, idle);
            ++guard;
        }
        return sim;
    };

    // Run twice with identical seed to guarantee bit-level determinism!
    MatchSimulation simA = runFullMatch(20270077ULL);
    MatchSimulation simB = runFullMatch(20270077ULL);

    REQUIRE(simA.IsFinished(), "Full 90-min match must reach FullTime cleanly without stalling");
    REQUIRE(simA.Stats().nanCount == 0, "Zero NaN physics anomalies allowed");
    REQUIRE(simA.Rules().homeScore == simB.Rules().homeScore &&
            simA.Rules().awayScore == simB.Rules().awayScore &&
            simA.Stats().home.passesAttempted == simB.Stats().home.passesAttempted &&
            simA.Stats().away.shots == simB.Stats().away.shots &&
            std::fabs(simA.Ball().pos.x - simB.Ball().pos.x) < 1e-6f,
            "Identical seed must produce 100% deterministic match output");

    const MatchStats& st = simA.Stats();
    const int totalPasses = st.home.passesAttempted + st.away.passesAttempted;
    const int totalShots = st.home.shots + st.away.shots;
    std::cout << "  [info] Full Match " << simA.Rules().homeScore << "-" << simA.Rules().awayScore
              << " | Poss " << st.HomePossessionPct() << "%/" << st.AwayPossessionPct() << "%"
              << " | Passes " << totalPasses
              << " | Shots " << totalShots
              << " | MatchUpInt " << (st.home.matchUpInterceptions + st.away.matchUpInterceptions)
              << " | Restarts " << st.restartCount << "\n";

    REQUIRE(totalPasses >= 35, "11v11 AI match should produce active passing play");
    REQUIRE(totalShots >= 2, "11v11 AI match should create shooting chances");
    REQUIRE(st.HomePossessionPct() > 15.0f && st.HomePossessionPct() < 85.0f, "Match should be competitive, not single-team deadlock");

    std::cout << "[PASS] test_full_match_11v11\n";
    return 0;
}
