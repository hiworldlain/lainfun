#pragma once

#include "LainFunSimCore/SimCoreExport.h"

namespace lainfun {

struct LAINFUNSIMCORE_API PhysicsConfig {
    // Pitch dimensions (FIFA standard 105m x 68m)
    float pitchLength = 105.0f;
    float pitchWidth = 68.0f;
    float goalWidth = 7.32f;
    float goalHeight = 2.44f;
    float goalDepth = 2.40f;
    float penaltyAreaLength = 16.5f;
    float penaltyAreaWidth = 40.32f;
    float goalAreaLength = 5.5f;
    float goalAreaWidth = 18.32f;

    // Ball aerodynamics & turf interaction
    float ballRadius = 0.11f;
    float ballMass = 0.43f;
    float gravity = 9.81f;
    float airDragCoeff = 0.012f;
    float magnusCoeff = 0.0115f;
    float turfRestitution = 0.62f;
    float turfRollingFriction = 1.15f;
    float turfSpinGrip = 0.34f;
    float spinDecayAir = 0.35f;
    float spinDecayGround = 1.85f;

    // Player kinematics, inertia & keyboard feel
    float baseMaxSprintSpeed = 9.45f;
    float baseDribbleSpeedRatio = 0.74f;
    float finesseDribbleSpeedRatio = 0.46f;
    float knockOnImpulseSpeed = 11.4f;
    float baseAcceleration = 13.8f;
    float baseDeceleration = 16.5f;
    float turnRateLowSpeedDeg = 430.0f;
    float turnRateHighSpeedDeg = 125.0f;
    float keyboardSteerSmoothRate = 11.5f;
    float firstTouchBaseBounce = 0.95f;
    float firstTouchSpeedFactor = 0.065f;
    float staminaSprintDrainPerSec = 0.022f;
    float staminaPressDrainPerSec = 0.016f;
    float staminaRecoveryPerSec = 0.014f;

    // PA2 passing, stunning kicks, finesse & dynamic volley
    float pa2AssistConeDeg = 32.0f;
    float pa2DirectionWeight = 0.68f;
    float pa2SafetyWeight = 0.32f;
    float stunningChargeTimeMultiplier = 1.35f;
    float stunningSpeedMultiplier = 1.26f;
    float stunningDipSpin = 24.0f;
    float finesseShotSideSpin = 28.0f;
    float dynamicVolleyMinHeight = 0.42f;
    float dynamicVolleyMaxHeight = 1.98f;
    float dynamicVolleyPowerBonus = 1.16f;

    // Defense: Match-up, shielding, physical contests & slide tackles
    float matchUpConeHalfAngleDeg = 38.0f;
    float matchUpInterceptRadius = 1.48f;
    float matchUpJockeySpeedRatio = 0.68f;
    float shieldingStrengthBonus = 1.28f;
    float shoulderContestRange = 1.18f;
    float imbalanceDurationSec = 0.62f;
    float slideTackleSpeed = 9.6f;
    float slideTackleDurationSec = 0.56f;

    // eFootball 2027 v6.2 style realistic goalkeeper
    float gkBaseReactionDelaySec = 0.21f;
    float gkOcclusionExtraDelaySec = 0.095f;
    float gkCloseRangeDistance = 11.5f;
    float gkCloseRangeAnticipationDamp = 0.38f;
    float gkMaxDiveSpeed = 7.45f;
    float gkCatchSpeedThreshold = 18.5f;
    float gkReboundPowerFactor = 0.42f;
    float gkRushSpeed = 7.8f;

    // Tactics & Match clock
    float offsideTrapPushMeters = 6.5f;
    float offsideTrapDurationSec = 2.4f;
    float defaultHalfDurationRealSec = 300.0f;

    float HalfLength() const { return pitchLength * 0.5f; }
    float HalfWidth() const { return pitchWidth * 0.5f; }

    static PhysicsConfig MakeDefault();
};

}  // namespace lainfun
