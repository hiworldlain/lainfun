#pragma once

#include "LainFunSimCore/MathTypes.h"
#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/SimCoreExport.h"

#include <vector>

namespace lainfun {

enum class BallKickKind : uint8_t {
    None = 0,
    DribbleTouch,
    KnockOn,
    GroundPass,
    ThroughPass,
    LoftedPass,
    StunningPass,
    NormalShot,
    FinesseShot,
    StunningShot,
    DynamicVolley,
    Clearance,
    GkSaveDeflection
};

struct LAINFUNSIMCORE_API BallState {
    Vec3 pos{0.0f, 0.0f, 0.11f};
    Vec3 vel{0.0f, 0.0f, 0.0f};
    // Angular velocity (rad/s):
    // - spin.z > 0 curves ball to the right of travel (+Y when traveling +X)
    // - spin along rightAxis = (-vy, vx, 0) produces topspin dipping downward (-Z)
    Vec3 spin{0.0f, 0.0f, 0.0f};

    int ownerPlayerId = -1;
    int lastTouchPlayerId = -1;
    int intendedReceiverId = -1;
    TeamSide lastTouchTeam = TeamSide::Home;
    BallKickKind lastKickKind = BallKickKind::None;
    int kickSequenceId = 0;

    // Shot/pass metadata for GK reaction, offside & debug visualization
    bool isShotInFlight = false;
    Vec3 kickOrigin{0.0f, 0.0f, 0.11f};
    Vec3 predictedLandingPos{0.0f, 0.0f, 0.11f};
    float predictedFlightTime = 0.0f;
    float timeSinceKick = 0.0f;
    bool hitWoodwork = false;
};

struct LAINFUNSIMCORE_API BallStepEvent {
    bool bounced = false;
    bool hitWoodwork = false;
    bool enteredHomeGoal = false;  // ball crossed x < -halfLen inside goal frame (Away scores!)
    bool enteredAwayGoal = false;  // ball crossed x > +halfLen inside goal frame (Home scores!)
    bool crossedOutOfBounds = false;
    Vec3 exitPoint{0.0f, 0.0f, 0.0f};
};

class LAINFUNSIMCORE_API BallPhysics {
public:
    static BallStepEvent StepSubstep(BallState& ball, const PhysicsConfig& cfg, float dt);

    // Predict where the ball will next hit z <= ballRadius (or stop on ground)
    static void PredictTrajectory(const BallState& ball, const PhysicsConfig& cfg,
                                  float maxHorizonSec, Vec3& outLandingPos, float& outTime,
                                  std::vector<Vec3>* outArcSamples = nullptr);

    // Helper: create topspin/backspin/sidespin vector in ball's horizontal travel frame
    // sideSpinRad > 0 bends right of travel; topSpinRad > 0 dips downward
    static Vec3 MakeKickSpin(const Vec2& travelDir, float sideSpinRad, float topSpinRad);

    static bool IsInsideGoalMouthY(float y, const PhysicsConfig& cfg);
};

}  // namespace lainfun
