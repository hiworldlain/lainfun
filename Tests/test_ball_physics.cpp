#include "LainFunSimCore/BallPhysics.h"
#include "LainFunSimCore/JsonConfigLoader.h"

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
    if (argc > 1) {
        std::string err;
        const bool loaded = JsonConfigLoader::LoadPhysicsConfigFromFile(std::string(argv[1]) + "/physics_config.json", cfg, &err);
        REQUIRE(loaded, "Failed to load physics_config.json: " + err);
    }

    // 1. Magnus side-spin bends right when spin.z > 0 and left when spin.z < 0
    {
        BallState ballRight;
        ballRight.pos = {0.0f, 0.0f, 1.0f};
        ballRight.vel = {24.0f, 0.0f, 3.0f};
        ballRight.spin = BallPhysics::MakeKickSpin({1.0f, 0.0f}, 28.0f, 0.0f);

        BallState ballLeft;
        ballLeft.pos = {0.0f, 0.0f, 1.0f};
        ballLeft.vel = {24.0f, 0.0f, 3.0f};
        ballLeft.spin = BallPhysics::MakeKickSpin({1.0f, 0.0f}, -28.0f, 0.0f);

        for (int i = 0; i < 90; ++i) {
            BallPhysics::StepSubstep(ballRight, cfg, 1.0f / 120.0f);
            BallPhysics::StepSubstep(ballLeft, cfg, 1.0f / 120.0f);
        }
        REQUIRE(ballRight.pos.y > 0.65f, "Positive sidespin must bend ball noticeably toward +Y");
        REQUIRE(ballLeft.pos.y < -0.65f, "Negative sidespin must bend ball noticeably toward -Y");
        REQUIRE(std::fabs(ballRight.pos.y + ballLeft.pos.y) < 0.05f, "Magnus left/right symmetry must hold");
    }

    // 2. Topspin dips faster than backspin
    {
        BallState topSpinBall;
        topSpinBall.pos = {0.0f, 0.0f, 0.8f};
        topSpinBall.vel = {26.0f, 0.0f, 6.0f};
        topSpinBall.spin = BallPhysics::MakeKickSpin({1.0f, 0.0f}, 0.0f, 26.0f);

        BallState backSpinBall = topSpinBall;
        backSpinBall.spin = BallPhysics::MakeKickSpin({1.0f, 0.0f}, 0.0f, -20.0f);

        Vec3 landTop, landBack;
        float tTop = 0.0f, tBack = 0.0f;
        BallPhysics::PredictTrajectory(topSpinBall, cfg, 4.0f, landTop, tTop);
        BallPhysics::PredictTrajectory(backSpinBall, cfg, 4.0f, landBack, tBack);
        REQUIRE(tTop < tBack - 0.12f, "Topspin shot must dip and land faster than backspin ball");
        REQUIRE(landTop.x < landBack.x - 1.5f, "Backspin lofted ball must carry farther before landing");
    }

    // 3. Turf bounce restitution & rolling friction bring ball to clean halt
    {
        BallState b;
        b.pos = {0.0f, 0.0f, 4.0f};
        b.vel = {10.0f, 0.0f, 0.0f};
        bool sawBounce = false;
        float peakAfterBounce = 0.0f;
        for (int i = 0; i < 1200; ++i) {
            const BallStepEvent ev = BallPhysics::StepSubstep(b, cfg, 1.0f / 120.0f);
            if (ev.bounced) sawBounce = true;
            if (sawBounce && b.pos.z > peakAfterBounce) peakAfterBounce = b.pos.z;
        }
        REQUIRE(sawBounce, "Dropped ball must bounce on turf");
        REQUIRE(peakAfterBounce < 2.2f && peakAfterBounce > 0.8f, "Turf restitution should damp peak realistically");
        REQUIRE(b.vel.Length() < 0.05f, "Turf rolling friction must eventually stop the ball");
        REQUIRE(std::fabs(b.pos.z - cfg.ballRadius) < 0.01f, "Settled ball rests cleanly on turf");
    }

    // 4. Goal line detection inside vs outside frame
    {
        BallState goalBall;
        goalBall.pos = {cfg.HalfLength() - 1.0f, 0.5f, 1.1f};
        goalBall.vel = {25.0f, 0.0f, 0.0f};
        bool scored = false;
        for (int i = 0; i < 60; ++i) {
            if (BallPhysics::StepSubstep(goalBall, cfg, 1.0f / 120.0f).enteredAwayGoal) {
                scored = true;
                break;
            }
        }
        REQUIRE(scored, "Shot inside goal frame must trigger enteredAwayGoal");

        BallState wideBall;
        wideBall.pos = {cfg.HalfLength() - 1.0f, cfg.goalWidth * 0.5f + 1.5f, 1.0f};
        wideBall.vel = {25.0f, 0.0f, 0.0f};
        bool out = false;
        for (int i = 0; i < 60; ++i) {
            const BallStepEvent ev = BallPhysics::StepSubstep(wideBall, cfg, 1.0f / 120.0f);
            REQUIRE(!ev.enteredAwayGoal, "Wide shot must never trigger goal");
            if (ev.crossedOutOfBounds) { out = true; break; }
        }
        REQUIRE(out, "Wide shot must cross out of bounds");
    }

    std::cout << "[PASS] test_ball_physics\n";
    return 0;
}
