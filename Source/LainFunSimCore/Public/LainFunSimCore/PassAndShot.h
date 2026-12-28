#pragma once

#include "LainFunSimCore/BallPhysics.h"
#include "LainFunSimCore/InputState.h"
#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/SimCoreExport.h"

#include <array>

namespace lainfun {

struct LAINFUNSIMCORE_API PA2TargetResult {
    int targetPlayerId = -1;
    Vec2 targetPoint{0.0f, 0.0f};
    Vec2 aimOrigin{0.0f, 0.0f};
    Vec2 rawAimDir{1.0f, 0.0f};
    float coneHalfAngleDeg = 32.0f;
    float score = 0.0f;
    bool valid = false;
};

struct LAINFUNSIMCORE_API KickExecutionEvent {
    bool kicked = false;
    BallKickKind kind = BallKickKind::None;
    int kickerPlayerId = -1;
    int intendedTargetId = -1;
    bool wasStunning = false;
    bool wasFinesse = false;
    bool wasDynamicVolley = false;
};

class LAINFUNSIMCORE_API PassAndShot {
public:
    // Evaluate PA2 teammate targeting inside the configured cone with direction + lane-safety weighting
    static PA2TargetResult SelectPA2Target(const PlayerRuntimeState& passer,
                                           const Vec2& rawAimDir,
                                           float power01,
                                           bool isThroughPass,
                                           bool isLoftedPass,
                                           const std::array<PlayerRuntimeState, 22>& players,
                                           const PhysicsConfig& cfg);

    // Check if an airborne loose ball is in the eFootball 2027 Dynamic Volley strike window
    static bool IsDynamicVolleyEligible(const PlayerRuntimeState& shooter,
                                        const BallState& ball,
                                        const PhysicsConfig& cfg);

    // Update charge state, handle Super Cancel interruption, and execute kick on release or full charge
    static KickExecutionEvent UpdatePlayerKickControls(PlayerRuntimeState& player,
                                                       const PlayerInputFrame& input,
                                                       BallState& ball,
                                                       const std::array<PlayerRuntimeState, 22>& players,
                                                       const PhysicsConfig& cfg,
                                                       float attackDirX,
                                                       DeterministicRng& rng,
                                                       float dt,
                                                       PA2TargetResult* outOverlay = nullptr);

    // Direct programmatic execution helpers (used by both Human release & AI decisions)
    static KickExecutionEvent ExecutePass(PlayerRuntimeState& passer,
                                          ActionChargeType passType,
                                          float power01,
                                          bool isStunning,
                                          const Vec2& aimDir,
                                          BallState& ball,
                                          const std::array<PlayerRuntimeState, 22>& players,
                                          const PhysicsConfig& cfg,
                                          DeterministicRng& rng,
                                          PA2TargetResult* outOverlay = nullptr);

    static KickExecutionEvent ExecuteShot(PlayerRuntimeState& shooter,
                                          float power01,
                                          bool isStunning,
                                          bool isFinesse,
                                          bool forceDynamicVolley,
                                          const Vec2& aimDir,
                                          float attackDirX,
                                          BallState& ball,
                                          const PhysicsConfig& cfg,
                                          DeterministicRng& rng);

    static KickExecutionEvent ExecuteClearance(PlayerRuntimeState& clearer,
                                               float attackDirX,
                                               BallState& ball,
                                               const PhysicsConfig& cfg,
                                               DeterministicRng& rng);
};

}  // namespace lainfun
