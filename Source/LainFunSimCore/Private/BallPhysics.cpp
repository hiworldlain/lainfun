#include "LainFunSimCore/BallPhysics.h"

#include <cmath>

namespace lainfun {

bool BallPhysics::IsInsideGoalMouthY(float y, const PhysicsConfig& cfg) {
    return std::fabs(y) <= (cfg.goalWidth * 0.5f - cfg.ballRadius);
}

Vec3 BallPhysics::MakeKickSpin(const Vec2& travelDir, float sideSpinRad, float topSpinRad) {
    const Vec2 d = travelDir.Normalized();
    if (d.LengthSq() < kEpsilon) {
        return {0.0f, topSpinRad, sideSpinRad};
    }
    // Right-hand perpendicular in our (X right, Y down, Z up) pitch plane:
    // For travel +X (1, 0), rightAxis = (0, +1, 0); Cross(rightAxis, +X) = (0, 0, -1) => downward dip!
    const Vec3 rightAxis{-d.y, d.x, 0.0f};
    return rightAxis * topSpinRad + Vec3{0.0f, 0.0f, sideSpinRad};
}

namespace {

bool ResolveGoalFrameCollisions(BallState& ball, const PhysicsConfig& cfg, BallStepEvent& ev) {
    const float halfLen = cfg.HalfLength();
    const float halfGoalW = cfg.goalWidth * 0.5f;
    const float postRadius = 0.06f + cfg.ballRadius;

    for (float signX : {-1.0f, 1.0f}) {
        const float goalX = signX * halfLen;
        if (std::fabs(ball.pos.x - goalX) > 0.35f) continue;

        // Left & right goalposts
        for (float signY : {-1.0f, 1.0f}) {
            const Vec2 postPos{goalX, signY * halfGoalW};
            if (ball.pos.z <= cfg.goalHeight + postRadius) {
                const Vec2 diff = ball.pos.XY() - postPos;
                const float dist = diff.Length();
                if (dist < postRadius && dist > kEpsilon) {
                    const Vec2 n = diff / dist;
                    ball.pos.x = postPos.x + n.x * postRadius;
                    ball.pos.y = postPos.y + n.y * postRadius;
                    const float vn = Vec2::Dot(ball.vel.XY(), n);
                    if (vn < 0.0f) {
                        ball.vel.x -= 1.72f * vn * n.x;
                        ball.vel.y -= 1.72f * vn * n.y;
                        ball.spin *= 0.65f;
                        ev.hitWoodwork = true;
                        ball.hitWoodwork = true;
                        return true;
                    }
                }
            }
        }

        // Crossbar
        if (std::fabs(ball.pos.y) <= halfGoalW + postRadius) {
            const float dx = ball.pos.x - goalX;
            const float dz = ball.pos.z - cfg.goalHeight;
            const float dist = std::sqrt(dx * dx + dz * dz);
            if (dist < postRadius && dist > kEpsilon) {
                const float nx = dx / dist;
                const float nz = dz / dist;
                ball.pos.x = goalX + nx * postRadius;
                ball.pos.z = cfg.goalHeight + nz * postRadius;
                const float vn = ball.vel.x * nx + ball.vel.z * nz;
                if (vn < 0.0f) {
                    ball.vel.x -= 1.72f * vn * nx;
                    ball.vel.z -= 1.72f * vn * nz;
                    ball.spin *= 0.65f;
                    ev.hitWoodwork = true;
                    ball.hitWoodwork = true;
                    return true;
                }
            }
        }
    }
    return false;
}

}  // namespace

BallStepEvent BallPhysics::StepSubstep(BallState& ball, const PhysicsConfig& cfg, float dt) {
    BallStepEvent ev;
    ball.timeSinceKick += dt;

    // If a player cleanly owns the ball while dribbling, kinematics updates ball pos directly
    if (ball.ownerPlayerId >= 0) {
        return ev;
    }

    const Vec3 prevPos = ball.pos;
    const float speed = ball.vel.Length();
    const bool onGround = (ball.pos.z <= cfg.ballRadius + 0.015f) && (std::fabs(ball.vel.z) < 0.35f);

    Vec3 accel{0.0f, 0.0f, -cfg.gravity};

    // Quadratic aerodynamic drag
    if (speed > kEpsilon) {
        accel += ball.vel * (-cfg.airDragCoeff * speed);
    }

    // Magnus aerodynamic force F_m ~ omega x v (curve + topspin dip + backspin float)
    if (speed > 0.5f && ball.spin.LengthSq() > 0.01f) {
        const Vec3 magnus = Vec3::Cross(ball.spin, ball.vel) * cfg.magnusCoeff;
        accel += magnus;
    }

    // Integrate velocity & position (semi-implicit Euler at 120Hz)
    ball.vel += accel * dt;
    ball.pos += ball.vel * dt;

    // Ground bounce & turf rolling interaction
    if (ball.pos.z <= cfg.ballRadius) {
        ball.pos.z = cfg.ballRadius;
        if (ball.vel.z < -0.55f) {
            // Bounce with restitution + spin-grip horizontal kick (topspin accelerates, backspin checks)
            ev.bounced = true;
            ball.vel.z = -ball.vel.z * cfg.turfRestitution;

            const Vec2 horizDir = ball.vel.XY().Normalized();
            if (horizDir.LengthSq() > kEpsilon) {
                const Vec3 rightAxis{-horizDir.y, horizDir.x, 0.0f};
                const float topSpinComp = Vec3::Dot(ball.spin, rightAxis);
                const float deltaTangential = topSpinComp * cfg.ballRadius * cfg.turfSpinGrip;
                ball.vel.x += horizDir.x * deltaTangential;
                ball.vel.y += horizDir.y * deltaTangential;
            }
            ball.vel.x *= 0.90f;
            ball.vel.y *= 0.90f;
            ball.spin *= 0.72f;
        } else {
            ball.vel.z = 0.0f;
            const Vec2 hv = ball.vel.XY();
            const float hSpeed = hv.Length();
            if (hSpeed > 0.02f) {
                const float decel = cfg.turfRollingFriction * dt;
                const float newSpeed = (hSpeed > decel) ? (hSpeed - decel) : 0.0f;
                const float scale = newSpeed / hSpeed;
                ball.vel.x *= scale;
                ball.vel.y *= scale;

                // Subtle residual turf curl from side-spin
                if (std::fabs(ball.spin.z) > 0.5f) {
                    const Vec2 rightAxis{-hv.y / hSpeed, hv.x / hSpeed};
                    ball.vel.x += rightAxis.x * ball.spin.z * 0.012f * dt;
                    ball.vel.y += rightAxis.y * ball.spin.z * 0.012f * dt;
                }
            } else {
                ball.vel.x = 0.0f;
                ball.vel.y = 0.0f;
            }
        }
    }

    // Decay spin
    const float spinDecay = onGround ? cfg.spinDecayGround : cfg.spinDecayAir;
    const float spinFactor = std::exp(-spinDecay * dt);
    ball.spin *= spinFactor;

    // Goalpost & crossbar reflections
    ResolveGoalFrameCollisions(ball, cfg, ev);

    // Goal line & out-of-bounds checks
    const float halfLen = cfg.HalfLength();
    const float halfWid = cfg.HalfWidth();

    if (ball.pos.x < -halfLen - cfg.ballRadius) {
        if (IsInsideGoalMouthY(ball.pos.y, cfg) && ball.pos.z <= cfg.goalHeight - cfg.ballRadius) {
            ev.enteredHomeGoal = true;
            ball.isShotInFlight = false;
            // Net damping inside goal
            if (ball.pos.x < -halfLen - cfg.goalDepth + cfg.ballRadius) {
                ball.pos.x = -halfLen - cfg.goalDepth + cfg.ballRadius;
                ball.vel *= -0.18f;
            }
        } else {
            ev.crossedOutOfBounds = true;
            ev.exitPoint = prevPos;
            ball.isShotInFlight = false;
        }
    } else if (ball.pos.x > halfLen + cfg.ballRadius) {
        if (IsInsideGoalMouthY(ball.pos.y, cfg) && ball.pos.z <= cfg.goalHeight - cfg.ballRadius) {
            ev.enteredAwayGoal = true;
            ball.isShotInFlight = false;
            if (ball.pos.x > halfLen + cfg.goalDepth - cfg.ballRadius) {
                ball.pos.x = halfLen + cfg.goalDepth - cfg.ballRadius;
                ball.vel *= -0.18f;
            }
        } else {
            ev.crossedOutOfBounds = true;
            ev.exitPoint = prevPos;
            ball.isShotInFlight = false;
        }
    } else if (std::fabs(ball.pos.y) > halfWid + cfg.ballRadius) {
        ev.crossedOutOfBounds = true;
        ev.exitPoint = prevPos;
        ball.isShotInFlight = false;
    }

    // Clear shot-in-flight once ball slows down significantly
    if (ball.isShotInFlight && ball.vel.LengthSq() < 4.0f) {
        ball.isShotInFlight = false;
    }

    return ev;
}

void BallPhysics::PredictTrajectory(const BallState& ball, const PhysicsConfig& cfg,
                                    float maxHorizonSec, Vec3& outLandingPos, float& outTime,
                                    std::vector<Vec3>* outArcSamples) {
    if (outArcSamples) {
        outArcSamples->clear();
        outArcSamples->push_back(ball.pos);
    }

    BallState sim = ball;
    sim.ownerPlayerId = -1;
    const float simDt = 1.0f / 60.0f;
    float elapsed = 0.0f;
    bool wasAirborne = (sim.pos.z > cfg.ballRadius + 0.12f) || (sim.vel.z > 0.6f);

    outLandingPos = sim.pos;
    outTime = 0.0f;

    int sampleCounter = 0;
    while (elapsed < maxHorizonSec) {
        const BallStepEvent ev = StepSubstep(sim, cfg, simDt);
        elapsed += simDt;
        ++sampleCounter;

        if (outArcSamples && (sampleCounter % 3 == 0)) {
            outArcSamples->push_back(sim.pos);
        }

        if (wasAirborne && (ev.bounced || sim.pos.z <= cfg.ballRadius + 0.02f)) {
            outLandingPos = sim.pos;
            outTime = elapsed;
            if (outArcSamples) outArcSamples->push_back(sim.pos);
            return;
        }
        if (!wasAirborne && sim.vel.XY().LengthSq() < 0.25f) {
            outLandingPos = sim.pos;
            outTime = elapsed;
            if (outArcSamples) outArcSamples->push_back(sim.pos);
            return;
        }
        if (ev.crossedOutOfBounds || ev.enteredHomeGoal || ev.enteredAwayGoal) {
            outLandingPos = sim.pos;
            outTime = elapsed;
            if (outArcSamples) outArcSamples->push_back(sim.pos);
            return;
        }
    }

    outLandingPos = sim.pos;
    outTime = elapsed;
}

}  // namespace lainfun
