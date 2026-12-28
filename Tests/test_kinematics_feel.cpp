#include "LainFunSimCore/PlayerKinematics.h"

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

    // 1. Velocity-coupled turning inertia: high-speed turn rate << low-speed turn rate
    {
        PlayerRuntimeState p;
        p.profile.attrs.speed = 88;
        p.profile.attrs.balance = 82;
        const float lowRate = PlayerKinematics::ComputeTurnRateRad(p, 1.5f, cfg);
        const float highRate = PlayerKinematics::ComputeTurnRateRad(p, 9.0f, cfg);
        REQUIRE(lowRate > highRate * 2.2f, "High-speed turning rate must be significantly tighter-limited than low-speed");
    }

    // 2. Keyboard 3-gear speed differentiation & smooth steering interpolation
    {
        auto runGear = [&](bool finesse, bool sprint) {
            PlayerRuntimeState p;
            p.playerId = 1;
            p.hasBall = true;
            BallState b;
            b.ownerPlayerId = 1;
            PlayerInputFrame in;
            in.isDigitalInput = true;
            in.moveX = 1.0f;
            in.finesseHeld = finesse;
            in.sprintValue = sprint ? 1.0f : 0.0f;
            for (int i = 0; i < 90; ++i) {
                PlayerKinematics::StepPlayerMovement(p, in, b, cfg, 1.0f / 60.0f);
            }
            return p.vel.XY().Length();
        };
        const float vFinesse = runGear(true, false);
        const float vNormal = runGear(false, false);
        const float vSprint = runGear(false, true);
        REQUIRE(vFinesse < vNormal * 0.72f, "Finesse dribble speed must be substantially slower than normal dribble");
        REQUIRE(vNormal < vSprint * 0.90f, "Sprint dribble must be noticeably faster than normal dribble");
    }

    // 3. First-touch trap quality scales with incoming speed and Ball Control attribute
    {
        PlayerRuntimeState eliteMid;
        eliteMid.playerId = 1;
        eliteMid.facingYaw = kPi;  // facing incoming +X ball cleanly
        eliteMid.profile.attrs.ballControl = 95;
        eliteMid.profile.attrs.tightPossession = 94;

        PlayerRuntimeState clumsyDef = eliteMid;
        clumsyDef.profile.attrs.ballControl = 55;
        clumsyDef.profile.attrs.tightPossession = 52;

        BallState fastBall1;
        fastBall1.vel = {22.0f, 0.0f, 0.2f};
        BallState fastBall2 = fastBall1;

        const float bounceElite = PlayerKinematics::ApplyFirstTouchTrap(eliteMid, fastBall1, cfg, {1.0f, 0.0f});
        const float bounceClumsy = PlayerKinematics::ApplyFirstTouchTrap(clumsyDef, fastBall2, cfg, {1.0f, 0.0f});
        REQUIRE(bounceElite < bounceClumsy * 0.72f, "Elite Ball Control must cushion first touch much tighter than low-rated player");
    }

    // 4. Stamina drains during sprint and reduces top sprint speed when fatigued
    {
        PlayerRuntimeState fresh;
        fresh.stamina = 1.0f;
        PlayerRuntimeState tired = fresh;
        tired.stamina = 0.15f;
        REQUIRE(PlayerKinematics::ComputeMaxSprintSpeed(fresh, cfg) >
                PlayerKinematics::ComputeMaxSprintSpeed(tired, cfg) + 1.0f,
                "Fatigued player must lose top sprint speed");
    }

    // 5. Knock-on double tap pushes ball ahead cleanly
    {
        PlayerRuntimeState p;
        p.playerId = 3;
        p.hasBall = true;
        p.facingYaw = 0.0f;
        BallState b;
        b.ownerPlayerId = 3;
        PlayerInputFrame in;
        in.moveX = 1.0f;
        in.sprintValue = 1.0f;
        in.sprintDoubleTap = true;
        PlayerKinematics::StepPlayerMovement(p, in, b, cfg, 1.0f / 60.0f);
        REQUIRE(b.ownerPlayerId == -1 && b.lastKickKind == BallKickKind::KnockOn, "Double-tap sprint should execute Knock-On touch");
        REQUIRE(b.vel.x > cfg.knockOnImpulseSpeed * 0.9f, "Knock-On ball velocity must surge forward");
    }

    std::cout << "[PASS] test_kinematics_feel\n";
    return 0;
}
