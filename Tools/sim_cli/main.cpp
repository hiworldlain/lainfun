#include "LainFunSimCore/JsonConfigLoader.h"
#include "LainFunSimCore/MatchSimulation.h"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

using namespace lainfun;

namespace {

void PrintUsage() {
    std::cout << "LainFun Headless 11v11 Simulation CLI\n"
              << "Usage: sim_cli [--data DIR] [--matches N] [--half-sec S] [--replay OUT.json] [--seed SEED]\n"
              << "               [--home-team IDX] [--away-team IDX]\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string dataDir = "Data";
    int numMatches = 4;
    float halfSec = 180.0f;  // 3 min real half -> fast full 90' telemetry
    std::string replayOut;
    uint64_t baseSeed = 20270001ULL;
    int homeIdx = 0;
    int awayIdx = 1;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--data" && i + 1 < argc) dataDir = argv[++i];
        else if (arg == "--matches" && i + 1 < argc) numMatches = std::atoi(argv[++i]);
        else if (arg == "--half-sec" && i + 1 < argc) halfSec = static_cast<float>(std::atof(argv[++i]));
        else if (arg == "--replay" && i + 1 < argc) replayOut = argv[++i];
        else if (arg == "--seed" && i + 1 < argc) baseSeed = static_cast<uint64_t>(std::strtoull(argv[++i], nullptr, 10));
        else if (arg == "--home-team" && i + 1 < argc) homeIdx = std::atoi(argv[++i]);
        else if (arg == "--away-team" && i + 1 < argc) awayIdx = std::atoi(argv[++i]);
        else if (arg == "--help") { PrintUsage(); return 0; }
    }

    PhysicsConfig cfg = PhysicsConfig::MakeDefault();
    std::string err;
    if (!JsonConfigLoader::LoadPhysicsConfigFromFile(dataDir + "/physics_config.json", cfg, &err)) {
        std::cerr << "[warn] Using default PhysicsConfig (" << err << ")\n";
    }

    std::vector<TeamProfile> teams;
    if (!JsonConfigLoader::LoadTeamsFromFile(dataDir + "/teams.json", teams, &err)) {
        std::cerr << "[warn] Using built-in teams (" << err << ")\n";
        teams = JsonConfigLoader::MakeBuiltInTeams();
    }

    std::cout << "=== LainFun 11v11 Headless Simulation Report ===\n";
    std::cout << "Loaded " << teams.size() << " clubs | Running " << numMatches
              << " matches (" << halfSec << "s/half)\n\n";

    int totGoals = 0, totShots = 0, totOnTarget = 0, totCloseShots = 0, totCloseGoals = 0;
    int totPassesAtt = 0, totPassesComp = 0, totMatchUpInt = 0, totTackles = 0;
    int totFouls = 0, totOffsides = 0, totSaves = 0, totRebounds = 0, totNaNs = 0;

    for (int m = 0; m < numMatches; ++m) {
        const int hIdx = (numMatches > 1 && m > 0) ? (m % static_cast<int>(teams.size())) : (homeIdx % static_cast<int>(teams.size()));
        const int aIdx = (numMatches > 1 && m > 0) ? ((m + 1) % static_cast<int>(teams.size())) : (awayIdx % static_cast<int>(teams.size()));

        MatchSimulation sim(cfg);
        MatchSetupConfig setup;
        setup.controlMode = MatchControlMode::AIvsAI;
        setup.aiDifficulty = AIDifficulty::Standard;
        setup.homeTeam = teams[hIdx];
        setup.awayTeam = teams[aIdx];
        setup.homeFormation = setup.homeTeam.defaultFormation;
        setup.homePlaystyle = setup.homeTeam.defaultStyle;
        setup.awayFormation = setup.awayTeam.defaultFormation;
        setup.awayPlaystyle = setup.awayTeam.defaultStyle;
        setup.halfDurationRealSec = halfSec;
        setup.randomSeed = baseSeed + static_cast<uint64_t>(m) * 97ULL;
        setup.recordReplay = (!replayOut.empty() && m == 0);
        sim.StartMatch(setup);

        const PlayerInputFrame idle{};
        int guard = 0;
        while (!sim.IsFinished() && guard < 120000) {
            sim.StepFrame(idle, idle);
            ++guard;
        }

        const MatchStats& st = sim.Stats();
        const double hAvgLine = (st.home.avgDefLineSamples > 0) ? (st.home.avgDefLineXSum / st.home.avgDefLineSamples) : 0.0;
        const double aAvgLine = (st.away.avgDefLineSamples > 0) ? (st.away.avgDefLineXSum / st.away.avgDefLineSamples) : 0.0;
        const float hPassPct = (st.home.passesAttempted > 0) ? (100.0f * st.home.passesCompleted / st.home.passesAttempted) : 0.0f;
        const float aPassPct = (st.away.passesAttempted > 0) ? (100.0f * st.away.passesCompleted / st.away.passesAttempted) : 0.0f;

        std::cout << std::fixed << std::setprecision(1);
        std::cout << "Match #" << (m + 1) << ": "
                  << setup.homeTeam.name << " (" << FormationToString(setup.homeFormation) << " / " << PlaystyleToString(setup.homePlaystyle) << ") "
                  << sim.Rules().homeScore << " - " << sim.Rules().awayScore << " "
                  << setup.awayTeam.name << " (" << FormationToString(setup.awayFormation) << " / " << PlaystyleToString(setup.awayPlaystyle) << ")\n";
        std::cout << "  Possession:  " << st.HomePossessionPct() << "% vs " << st.AwayPossessionPct() << "%\n";
        std::cout << "  Shots (SoT): " << st.home.shots << " (" << st.home.shotsOnTarget << ") vs "
                  << st.away.shots << " (" << st.away.shotsOnTarget << ")\n";
        std::cout << "  Passes:      " << st.home.passesCompleted << "/" << st.home.passesAttempted << " (" << hPassPct << "%) vs "
                  << st.away.passesCompleted << "/" << st.away.passesAttempted << " (" << aPassPct << "%)\n";
        std::cout << "  Match-Up Int:" << st.home.matchUpInterceptions << " vs " << st.away.matchUpInterceptions
                  << " | Tackles: " << st.home.tacklesWon << " vs " << st.away.tacklesWon
                  << " | GK Saves(Reb): " << st.home.gkSaves << "(" << st.home.gkRebounds << ") vs "
                  << st.away.gkSaves << "(" << st.away.gkRebounds << ")\n";
        std::cout << "  Offsides:    " << st.home.offsides << " vs " << st.away.offsides
                  << " | Fouls(Y/R): " << st.home.foulsCommitted << "(" << st.home.yellowCards << "/" << st.home.redCards << ") vs "
                  << st.away.foulsCommitted << "(" << st.away.yellowCards << "/" << st.away.redCards << ")\n";
        std::cout << "  Avg DefLine: " << hAvgLine << "m vs " << aAvgLine << "m | Restarts: " << st.restartCount
                  << " | NaNs: " << st.nanCount << "\n\n";

        totGoals += st.home.goals + st.away.goals;
        totShots += st.home.shots + st.away.shots;
        totOnTarget += st.home.shotsOnTarget + st.away.shotsOnTarget;
        totCloseShots += st.home.closeRangeShots + st.away.closeRangeShots;
        totCloseGoals += st.home.closeRangeGoals + st.away.closeRangeGoals;
        totPassesAtt += st.home.passesAttempted + st.away.passesAttempted;
        totPassesComp += st.home.passesCompleted + st.away.passesCompleted;
        totMatchUpInt += st.home.matchUpInterceptions + st.away.matchUpInterceptions;
        totTackles += st.home.tacklesWon + st.away.tacklesWon;
        totFouls += st.home.foulsCommitted + st.away.foulsCommitted;
        totOffsides += st.home.offsides + st.away.offsides;
        totSaves += st.home.gkSaves + st.away.gkSaves;
        totRebounds += st.home.gkRebounds + st.away.gkRebounds;
        totNaNs += st.nanCount;

        if (!replayOut.empty() && m == 0) {
            // Export at 20fps (stride 3) to keep browser replay smooth and compact!
            if (sim.Recorder().SaveToJsonFile(replayOut, st, 3)) {
                std::cout << "[OK] Saved tactical replay (" << sim.Recorder().FrameCount()
                          << " captured frames, stride=3) to " << replayOut << "\n\n";
            } else {
                std::cerr << "[ERR] Failed writing replay JSON to " << replayOut << "\n";
                return 1;
            }
        }
    }

    const float passAcc = (totPassesAtt > 0) ? (100.0f * totPassesComp / totPassesAtt) : 0.0f;
    const float closeConv = (totCloseShots > 0) ? (100.0f * totCloseGoals / totCloseShots) : 0.0f;
    std::cout << "=== Aggregate Summary (" << numMatches << " Matches) ===\n"
              << "  Avg Goals/Match:     " << (static_cast<float>(totGoals) / numMatches) << "\n"
              << "  Avg Shots/Match:     " << (static_cast<float>(totShots) / numMatches)
              << " (On Target: " << (static_cast<float>(totOnTarget) / numMatches) << ")\n"
              << "  Close-Range Conv:    " << totCloseGoals << "/" << totCloseShots << " (" << closeConv << "%)\n"
              << "  Pass Accuracy:       " << passAcc << "% (" << totPassesComp << "/" << totPassesAtt << ")\n"
              << "  Match-Up Intercepts: " << totMatchUpInt << " | Clean Tackles: " << totTackles << "\n"
              << "  GK Saves (Rebounds): " << totSaves << " (" << totRebounds << ")\n"
              << "  Fouls / Offsides:    " << totFouls << " / " << totOffsides << "\n"
              << "  Total NaN Errors:    " << totNaNs << "\n";

    return (totNaNs == 0) ? 0 : 1;
}
