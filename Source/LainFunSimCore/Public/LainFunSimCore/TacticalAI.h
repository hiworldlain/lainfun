#pragma once

#include "LainFunSimCore/BallPhysics.h"
#include "LainFunSimCore/InputState.h"
#include "LainFunSimCore/PassAndShot.h"
#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/SimCoreExport.h"

#include <array>

namespace lainfun {

struct LAINFUNSIMCORE_API TeamTacticalState {
    FormationId formation = FormationId::F433;
    TeamPlaystyle playstyle = TeamPlaystyle::Possession;
    float offsideTrapTimer = 0.0f;
    float offsideLineX = 0.0f;       // True 2nd-last defender X coordinate
    float counterSurgeTimer = 0.0f;  // Activated right after winning possession in QuickCounter
    int secondManPressPlayerId = -1;
};

class LAINFUNSIMCORE_API TacticalAI {
public:
    // Normalized base coordinates (x in [-1..1] attacking +X, y in [-1..1] width) for slot 0..10
    static Vec2 GetFormationBaseSlot(FormationId formation, int slotIndex);

    // Compute world-space tactical anchor for a player given ball location, possession & playstyle
    static Vec2 ComputeFormationAnchor(FormationId formation,
                                       TeamPlaystyle playstyle,
                                       int slotIndex,
                                       float attackDirX,
                                       bool teamHasBall,
                                       const Vec2& ballPos,
                                       float offsideTrapTimer,
                                       float counterSurgeTimer,
                                       const PhysicsConfig& cfg);

    // Compute defending team's true offside line X (2nd-last active defender)
    static float ComputeOffsideLineX(TeamSide defendingTeam,
                                     float defendingTeamAttackDirX,
                                     const std::array<PlayerRuntimeState, 22>& players,
                                     const PhysicsConfig& cfg);

    // Pick best outfield defender for human cursor switch or 2nd-man press
    static int SelectBestDefender(TeamSide team,
                                  const BallState& ball,
                                  const std::array<PlayerRuntimeState, 22>& players,
                                  int excludePlayerId = -1);

    // Generate complete AI PlayerInputFrame (and optional direct kick action) for an AI-controlled player
    static PlayerInputFrame ComputeAIInput(PlayerRuntimeState& player,
                                           const std::array<PlayerRuntimeState, 22>& players,
                                           BallState& ball,
                                           const TeamTacticalState& ownTactics,
                                           const TeamTacticalState& oppTactics,
                                           float attackDirX,
                                           AIDifficulty difficulty,
                                           const PhysicsConfig& cfg,
                                           DeterministicRng& rng,
                                           float dt,
                                           bool& outWantsPress,
                                           bool& outWantsSlide,
                                           KickExecutionEvent& outKickEvent);
};

}  // namespace lainfun
