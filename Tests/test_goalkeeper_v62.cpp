#include "LainFunSimCore/GoalkeeperAI.h"
#include "LainFunSimCore/PassAndShot.h"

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
    DeterministicRng rng(9001);

    // 1. Sightline occlusion adds realistic reaction delay
    {
        std::array<PlayerRuntimeState, 22> players{};
        for (int i = 0; i < 22; ++i) {
            players[i].playerId = i;
            players[i].team = (i < 11) ? TeamSide::Home : TeamSide::Away;
            players[i].slotIndex = i % 11;
            players[i].pos = {-40.0f, -30.0f, 0.0f};
        }
        players[11].pos = {cfg.HalfLength() - 2.0f, 0.0f, 0.0f};
        players[11].profile.attrs.gkReflex = 88;
        const Vec2 shotOrigin{cfg.HalfLength() - 16.0f, 0.0f};

        const bool clearOcc = GoalkeeperAI::IsSightlineOccluded(players[11], shotOrigin, players);
        REQUIRE(!clearOcc, "Empty sightline should not be occluded");

        players[13].pos = {cfg.HalfLength() - 8.5f, 0.2f, 0.0f};  // Defender blocking GK view
        const bool blockedOcc = GoalkeeperAI::IsSightlineOccluded(players[11], shotOrigin, players);
        REQUIRE(blockedOcc, "Defender in shooting ray must occlude GK sightline");

        const float dClear = GoalkeeperAI::ComputeReactionDelay(players[11], false, cfg);
        const float dBlock = GoalkeeperAI::ComputeReactionDelay(players[11], true, cfg);
        REQUIRE(dBlock > dClear + 0.07f, "Occluded sightline must noticeably increase GK reaction delay");
    }

    // 2. eFootball 2027 v6.2 Close-range 1v1 conversion test: composed box finishes beat GK realistically (not 95% super-saves!)
    {
        int goals = 0;
        int saves = 0;
        int rebounds = 0;
        const int trials = 80;
        const float goalX = cfg.HalfLength();

        for (int t = 0; t < trials; ++t) {
            std::array<PlayerRuntimeState, 22> players{};
            for (int i = 0; i < 22; ++i) {
                players[i].playerId = i;
                players[i].team = (i < 11) ? TeamSide::Home : TeamSide::Away;
                players[i].slotIndex = i % 11;
                players[i].pos = {-40.0f, -30.0f, 0.0f};
            }
            // Striker clean 1v1 at 9.5m out aiming bottom corner
            auto& striker = players[9];
            striker.pos = {goalX - 9.5f, (t % 2 == 0) ? -1.4f : 1.4f, 0.0f};
            striker.facingYaw = 0.0f;
            striker.hasBall = true;
            striker.profile.attrs.finishing = 90;
            striker.profile.attrs.curl = 85;

            auto& gk = players[11];
            gk.pos = {goalX - 2.2f, 0.0f, 0.0f};
            gk.facingYaw = kPi;
            gk.profile.attrs.gkReflex = 88;

            BallState ball;
            ball.ownerPlayerId = 9;
            ball.pos = {striker.pos.x + 0.5f, striker.pos.y, cfg.ballRadius};
            const Vec2 aimDir = {1.0f, (t % 2 == 0) ? 0.78f : -0.78f};  // aim far corner!
            PassAndShot::ExecuteShot(striker, 0.62f, false, (t % 3 == 0), false, aimDir, 1.0f, ball, cfg, rng);

            for (int f = 0; f < 90; ++f) {
                const GkSaveEvent sev = GoalkeeperAI::StepGoalkeeper(gk, ball, players, cfg, goalX, false, rng, 1.0f / 60.0f);
                if (sev.saved) {
                    ++saves;
                    if (sev.parriedRebound) ++rebounds;
                    break;
                }
                bool ended = false;
                for (int s = 0; s < 2; ++s) {
                    const BallStepEvent bev = BallPhysics::StepSubstep(ball, cfg, 1.0f / 120.0f);
                    if (bev.enteredAwayGoal) { ++goals; ended = true; break; }
                    if (bev.crossedOutOfBounds) { ended = true; break; }
                }
                if (ended) break;
            }
        }

        const float convRate = static_cast<float>(goals) / static_cast<float>(trials);
        std::cout << "  [info] 1v1 close-range trials=" << trials
                  << " goals=" << goals << " (" << (convRate * 100.0f) << "%)"
                  << " saves=" << saves << " rebounds=" << rebounds << "\n";
        REQUIRE(convRate >= 0.40f && convRate <= 0.88f, "v6.2 1v1 close-range conversion rate must stay realistic (40%..88%)");
    }

    // 3. Manual GK Rush Out advances keeper briskly toward attacker/ball
    {
        std::array<PlayerRuntimeState, 22> players{};
        players[11].playerId = 11;
        players[11].team = TeamSide::Away;
        players[11].slotIndex = 0;
        players[11].pos = {cfg.HalfLength() - 2.0f, 0.0f, 0.0f};
        BallState ball;
        ball.pos = {cfg.HalfLength() - 18.0f, 0.0f, cfg.ballRadius};
        ball.ownerPlayerId = 9;
        players[9].team = TeamSide::Home;
        players[9].pos = ball.pos;

        const float startX = players[11].pos.x;
        for (int i = 0; i < 60; ++i) {
            GoalkeeperAI::StepGoalkeeper(players[11], ball, players, cfg, cfg.HalfLength(), true, rng, 1.0f / 60.0f);
        }
        REQUIRE(players[11].pos.x < startX - 4.5f, "Manual GK Rush Out must decisively advance keeper off the line");
    }

    std::cout << "[PASS] test_goalkeeper_v62\n";
    return 0;
}
