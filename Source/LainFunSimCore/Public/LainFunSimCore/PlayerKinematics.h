#pragma once

#include "LainFunSimCore/BallPhysics.h"
#include "LainFunSimCore/InputState.h"
#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/SimCoreExport.h"

namespace lainfun {

class LAINFUNSIMCORE_API PlayerKinematics {
public:
    static float ComputeMaxSprintSpeed(const PlayerRuntimeState& p, const PhysicsConfig& cfg);
    static float ComputeTurnRateRad(const PlayerRuntimeState& p, float currentSpeed, const PhysicsConfig& cfg);

    // Step player movement, inertia, CoM lean, keyboard smooth steering, stamina, knock-on, dribble ball sync
    static void StepPlayerMovement(PlayerRuntimeState& p,
                                   const PlayerInputFrame& input,
                                   BallState& ball,
                                   const PhysicsConfig& cfg,
                                   float dt);

    // Evaluate realistic PES first-touch trap bounce distance & lock timer when receiving a pass/loose ball
    static float ApplyFirstTouchTrap(PlayerRuntimeState& p,
                                     BallState& ball,
                                     const PhysicsConfig& cfg,
                                     const Vec2& desiredExitDir);
};

}  // namespace lainfun
