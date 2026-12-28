#pragma once

#include "LainFunSimCore/BallPhysics.h"
#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/SimCoreExport.h"

#include <array>

namespace lainfun {

struct LAINFUNSIMCORE_API GkSaveEvent {
    bool saved = false;
    bool caughtCleanly = false;
    bool parriedRebound = false;
    int gkPlayerId = -1;
};

class LAINFUNSIMCORE_API GoalkeeperAI {
public:
    // Check if defenders/attackers obstruct the GK's sightline to the kick origin
    static bool IsSightlineOccluded(const PlayerRuntimeState& gk,
                                    const Vec2& shotOrigin,
                                    const std::array<PlayerRuntimeState, 22>& players);

    // Compute realistic reaction delay (eFootball 2027 v6.2: no supernatural instant close-range anticipation)
    static float ComputeReactionDelay(const PlayerRuntimeState& gk,
                                      bool occluded,
                                      const PhysicsConfig& cfg);

    // Step goalkeeper positioning, manual rush out (Y/I held), shot reaction, diving & catch/parry saves
    static GkSaveEvent StepGoalkeeper(PlayerRuntimeState& gk,
                                      BallState& ball,
                                      const std::array<PlayerRuntimeState, 22>& players,
                                      const PhysicsConfig& cfg,
                                      float ownGoalX,
                                      bool manualRushOut,
                                      DeterministicRng& rng,
                                      float dt);
};

}  // namespace lainfun
