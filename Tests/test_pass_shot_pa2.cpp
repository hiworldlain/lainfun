#include "LainFunSimCore/PassAndShot.h"

#include <cmath>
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
    DeterministicRng rng(42);

    std::array<PlayerRuntimeState, 22> players{};
    for (int i = 0; i < 22; ++i) {
        players[i].playerId = i;
        players[i].team = (i < 11) ? TeamSide::Home : TeamSide::Away;
        players[i].slotIndex = i % 11;
        players[i].pos = {-40.0f, -30.0f, 0.0f};  // park away
    }

    // 1. PA2 target selection picks open teammate inside cone and avoids blocked passing lane
    {
        players[6].pos = {0.0f, 0.0f, 0.0f};
        players[6].facingYaw = 0.0f;
        // Teammate A slightly off-angle but wide open
        players[8].pos = {15.0f, -3.5f, 0.0f};
        // Teammate B straight ahead but heavily blocked by opponent sitting right on the lane
        players[9].pos = {15.0f, 0.5f, 0.0f};
        players[15].pos = {7.5f, 0.25f, 0.0f};  // opponent blocking lane to #9

        const PA2TargetResult target = PassAndShot::SelectPA2Target(
            players[6], {1.0f, -0.10f}, 0.50f, false, false, players, cfg);
        REQUIRE(target.valid, "PA2 must find a valid teammate in cone");
        REQUIRE(target.targetPlayerId == 8, "PA2 safety weighting should prefer open lane teammate #8 over blocked #9");
    }

    // 2. Stunning shot delivers higher velocity and stronger dipping topspin than regular shot
    {
        PlayerRuntimeState shooter = players[9];
        shooter.pos = {34.0f, 0.0f, 0.0f};
        shooter.facingYaw = 0.0f;
        shooter.hasBall = true;
        shooter.profile.attrs.finishing = 90;

        BallState normalBall;
        normalBall.ownerPlayerId = 9;
        normalBall.pos = {34.5f, 0.0f, cfg.ballRadius};
        PassAndShot::ExecuteShot(shooter, 0.68f, false, false, false, {1.0f, 0.2f}, 1.0f, normalBall, cfg, rng);

        shooter.hasBall = true;
        BallState stunBall;
        stunBall.ownerPlayerId = 9;
        stunBall.pos = {34.5f, 0.0f, cfg.ballRadius};
        PassAndShot::ExecuteShot(shooter, 0.68f, true, false, false, {1.0f, 0.2f}, 1.0f, stunBall, cfg, rng);

        REQUIRE(stunBall.lastKickKind == BallKickKind::StunningShot, "Stunning flag must produce StunningShot");
        REQUIRE(stunBall.vel.XY().Length() > normalBall.vel.XY().Length() * 1.15f, "Stunning shot must travel much faster");
        REQUIRE(stunBall.spin.Length() > normalBall.spin.Length() * 2.0f, "Stunning shot must carry heavy dipping spin");
    }

    // 3. Finesse shot imparts strong side-spin curl
    {
        PlayerRuntimeState shooter = players[9];
        shooter.pos = {34.0f, 8.0f, 0.0f};
        shooter.facingYaw = -0.3f;
        shooter.hasBall = true;
        shooter.profile.attrs.curl = 92;

        BallState finBall;
        finBall.ownerPlayerId = 9;
        finBall.pos = {34.5f, 7.8f, cfg.ballRadius};
        PassAndShot::ExecuteShot(shooter, 0.60f, false, true, false, {1.0f, -0.5f}, 1.0f, finBall, cfg, rng);
        REQUIRE(finBall.lastKickKind == BallKickKind::FinesseShot, "Finesse flag must produce FinesseShot");
        REQUIRE(std::fabs(finBall.spin.z) > 18.0f, "Finesse shot must impart high Magnus side-spin");
    }

    // 4. Dynamic Volley height window validation (eFootball 2027 v6.0)
    {
        PlayerRuntimeState striker = players[9];
        striker.pos = {38.0f, 0.0f, 0.0f};
        striker.hasBall = false;

        BallState airborne;
        airborne.ownerPlayerId = -1;
        airborne.pos = {38.9f, 0.2f, 1.15f};
        REQUIRE(PassAndShot::IsDynamicVolleyEligible(striker, airborne, cfg), "Ball at 1.15m within reach must allow Dynamic Volley");

        BallState groundBall = airborne;
        groundBall.pos.z = cfg.ballRadius;
        REQUIRE(!PassAndShot::IsDynamicVolleyEligible(striker, groundBall, cfg), "Ball on turf must not trigger Dynamic Volley");
    }

    // 5. Super Cancel immediately aborts buffered kick charge
    {
        PlayerRuntimeState p = players[6];
        p.hasBall = true;
        BallState b;
        b.ownerPlayerId = 6;
        PlayerInputFrame holdIn;
        holdIn.shootHeld = true;
        PassAndShot::UpdatePlayerKickControls(p, holdIn, b, players, cfg, 1.0f, rng, 0.15f);
        REQUIRE(p.chargeType == ActionChargeType::Shoot && p.chargePower > 0.2f, "Holding shoot must build charge");

        PlayerInputFrame cancelIn;
        cancelIn.shootHeld = true;
        cancelIn.superCancelHeld = true;
        const KickExecutionEvent ev = PassAndShot::UpdatePlayerKickControls(p, cancelIn, b, players, cfg, 1.0f, rng, 0.016f);
        REQUIRE(!ev.kicked && p.chargeType == ActionChargeType::None && p.chargePower == 0.0f,
                "Super Cancel must immediately wipe charge without kicking");
    }

    std::cout << "[PASS] test_pass_shot_pa2\n";
    return 0;
}
