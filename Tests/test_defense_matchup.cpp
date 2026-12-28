#include "LainFunSimCore/PhysicalDefense.h"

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
    DeterministicRng rng(2027);

    // 1. Match-up intercepts passes entering cone while rejecting balls outside cone or overhead
    {
        int intercepted = 0;
        for (int trial = 0; trial < 40; ++trial) {
            PlayerRuntimeState def;
            def.playerId = 14;
            def.team = TeamSide::Away;
            def.pos = {10.0f, 0.0f, 0.0f};
            def.facingYaw = kPi;  // facing incoming pass from -X
            def.isMatchUp = true;
            def.profile.attrs.defAwareness = 88;
            def.profile.attrs.tackling = 88;

            BallState b;
            b.ownerPlayerId = -1;
            b.lastTouchTeam = TeamSide::Home;
            b.lastTouchPlayerId = 6;
            b.pos = {8.8f, 0.25f, 0.25f};
            b.vel = {14.0f, 0.0f, 0.0f};
            b.timeSinceKick = 0.5f;

            if (PhysicalDefense::TryMatchUpIntercept(def, b, cfg, rng)) {
                ++intercepted;
            }
        }
        REQUIRE(intercepted >= 20, "Match-up cone should reliably intercept ground passes in front of elite defender");

        // Overhead lofted pass (z=2.4m) must NOT be intercepted by Match-up
        PlayerRuntimeState def;
        def.playerId = 14;
        def.team = TeamSide::Away;
        def.pos = {10.0f, 0.0f, 0.0f};
        def.facingYaw = kPi;
        def.isMatchUp = true;
        BallState highBall;
        highBall.lastTouchTeam = TeamSide::Home;
        highBall.pos = {9.0f, 0.0f, 2.4f};
        highBall.vel = {14.0f, 0.0f, 0.0f};
        highBall.timeSinceKick = 0.5f;
        REQUIRE(!PhysicalDefense::TryMatchUpIntercept(def, highBall, cfg, rng), "Overhead lofted pass must clear Match-up cone");
    }

    // 2. Shielding physically protects strong carrier significantly better than unshielded carrier
    {
        auto runContests = [&](bool shielding) {
            int retained = 0;
            for (int trial = 0; trial < 60; ++trial) {
                std::array<PlayerRuntimeState, 22> players{};
                for (int i = 0; i < 22; ++i) {
                    players[i].playerId = i;
                    players[i].team = (i < 11) ? TeamSide::Home : TeamSide::Away;
                    players[i].slotIndex = i % 11;
                    players[i].pos = {-40.0f, -30.0f, 0.0f};
                }
                players[9].pos = {5.0f, 0.0f, 0.0f};
                players[9].facingYaw = 0.0f;
                players[9].hasBall = true;
                players[9].isShielding = shielding;
                players[9].profile.attrs.physical = 86;
                players[9].profile.attrs.balance = 84;

                players[13].pos = {5.6f, 0.7f, 0.0f};
                players[13].facingYaw = -kHalfPi;
                players[13].profile.attrs.physical = 84;
                players[13].profile.attrs.tackling = 84;

                BallState b;
                b.ownerPlayerId = 9;
                b.pos = {5.5f, 0.0f, cfg.ballRadius};
                std::array<bool, 22> press{};
                press[13] = true;

                const DefenseEvent ev = PhysicalDefense::ResolveDefensiveContests(players, b, cfg, 1.0f, rng, press);
                if (!ev.tackledCleanly) ++retained;
            }
            return retained;
        };
        const int shieldRetain = runContests(true);
        const int openRetain = runContests(false);
        REQUIRE(shieldRetain > openRetain + 12, "Shielding must substantially increase possession retention in shoulder contests");
    }

    // 3. Reckless man-first slide tackle from behind inside penalty box triggers foul + penalty!
    {
        std::array<PlayerRuntimeState, 22> players{};
        for (int i = 0; i < 22; ++i) {
            players[i].playerId = i;
            players[i].team = (i < 11) ? TeamSide::Home : TeamSide::Away;
            players[i].slotIndex = i % 11;
            players[i].pos = {-40.0f, -30.0f, 0.0f};
        }
        // Home striker inside Away's penalty area (+42m, 0)
        players[9].pos = {42.0f, 0.0f, 0.0f};
        players[9].facingYaw = 0.0f;
        players[9].hasBall = true;

        // Away defender sliding straight into carrier's heels from behind, far from ball (which is 1.4m ahead)
        players[13].pos = {41.35f, 0.0f, 0.0f};
        players[13].slideTackleTimer = 0.35f;
        players[13].slideDir = {1.0f, 0.0f};
        players[13].slideHitBall = false;

        BallState b;
        b.ownerPlayerId = 9;
        b.pos = {43.1f, 0.0f, cfg.ballRadius};
        std::array<bool, 22> press{};

        const DefenseEvent ev = PhysicalDefense::ResolveDefensiveContests(players, b, cfg, 1.0f, rng, press);
        REQUIRE(ev.foulCommitted && ev.insidePenaltyBox, "Late slide tackle from behind inside box must award penalty foul");
        REQUIRE(ev.yellowCard || ev.redCard, "Slide tackle from behind must draw disciplinary card");
    }

    std::cout << "[PASS] test_defense_matchup\n";
    return 0;
}
