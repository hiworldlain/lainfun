#pragma once

#include "LainFunSimCore/BallPhysics.h"
#include "LainFunSimCore/InputState.h"
#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/SimCoreExport.h"

#include <array>

namespace lainfun {

struct LAINFUNSIMCORE_API DefenseEvent {
    bool interceptedByMatchUp = false;
    bool tackledCleanly = false;
    bool foulCommitted = false;
    bool yellowCard = false;
    bool redCard = false;
    bool insidePenaltyBox = false;
    int defenderId = -1;
    int victimId = -1;
    Vec2 foulSpot{0.0f, 0.0f};
};

class LAINFUNSIMCORE_API PhysicalDefense {
public:
    // Start a slide tackle lunge if eligible
    static bool TryStartSlideTackle(PlayerRuntimeState& defender,
                                    const Vec2& dir,
                                    const PhysicsConfig& cfg);

    // Check Match-up passing-lane interception cone for a defender on an in-flight loose ball
    static bool TryMatchUpIntercept(PlayerRuntimeState& defender,
                                    BallState& ball,
                                    const PhysicsConfig& cfg,
                                    DeterministicRng& rng);

    // Resolve standing press, shoulder-to-shoulder physical contest, shielding hold-up, and slide tackles
    static DefenseEvent ResolveDefensiveContests(std::array<PlayerRuntimeState, 22>& players,
                                                 BallState& ball,
                                                 const PhysicsConfig& cfg,
                                                 float homeAttackDirX,
                                                 DeterministicRng& rng,
                                                 const std::array<bool, 22>& pressRequested);
};

}  // namespace lainfun
