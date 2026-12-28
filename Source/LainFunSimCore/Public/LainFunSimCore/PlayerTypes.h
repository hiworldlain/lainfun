#pragma once

#include "LainFunSimCore/MathTypes.h"
#include "LainFunSimCore/SimCoreExport.h"

#include <cstdint>
#include <string>
#include <vector>

namespace lainfun {

enum class TeamSide : uint8_t {
    Home = 0,
    Away = 1
};

inline TeamSide OppositeSide(TeamSide side) {
    return (side == TeamSide::Home) ? TeamSide::Away : TeamSide::Home;
}

enum class PreferredFoot : uint8_t {
    Right = 0,
    Left = 1
};

enum class FormationId : uint8_t {
    F433 = 0,
    F4231 = 1,
    F352 = 2
};

enum class TeamPlaystyle : uint8_t {
    Possession = 0,
    QuickCounter = 1,
    HighPress = 2
};

enum class AIDifficulty : uint8_t {
    Beginner = 0,
    Standard = 1,
    Superstar = 2
};

enum class MatchControlMode : uint8_t {
    PlayerVsAI = 0,
    Local2P = 1,
    AIvsAI = 2
};

enum class PlayerRole : uint8_t {
    GK = 0,
    CB,
    LB,
    RB,
    DMF,
    CMF,
    AMF,
    LMF,
    RMF,
    LWF,
    RWF,
    CF
};

enum class PlayerArchetype : uint8_t {
    SweeperKeeper = 0,
    DefensiveKeeper,
    BuildUpCB,
    Destroyer,
    AttackingFullback,
    DefensiveFullback,
    AnchorMan,
    Orchestrator,
    BoxToBox,
    CreativePlaymaker,
    HolePlayer,
    ProlificWinger,
    GoalPoacher,
    DeepLyingForward
};

enum class ActionChargeType : uint8_t {
    None = 0,
    ShortPass,
    ThroughPass,
    LoftedPass,
    Shoot,
    Clear
};

// 14 core eFootball-inspired physical & technical attributes (scale 40..99)
struct LAINFUNSIMCORE_API PlayerAttributes {
    int speed = 78;
    int accel = 78;
    int ballControl = 78;
    int tightPossession = 78;
    int lowPass = 78;
    int loftedPass = 75;
    int finishing = 72;
    int curl = 74;
    int physical = 76;
    int balance = 78;
    int defAwareness = 70;
    int tackling = 70;
    int gkReflex = 40;
    int stamina = 82;

    static float Norm(int attr) {
        return ClampVal((static_cast<float>(attr) - 40.0f) / 59.0f, 0.0f, 1.0f);
    }
};

struct LAINFUNSIMCORE_API PlayerProfile {
    std::string name = "Player";
    int number = 10;
    PlayerRole role = PlayerRole::CMF;
    PlayerArchetype archetype = PlayerArchetype::BoxToBox;
    PreferredFoot foot = PreferredFoot::Right;
    float height = 1.80f;
    float weight = 75.0f;
    PlayerAttributes attrs;
};

struct LAINFUNSIMCORE_API TeamProfile {
    std::string id = "default_team";
    std::string name = "Default FC";
    std::string shortName = "DEF";
    float primaryColor[3] = {0.15f, 0.40f, 0.85f};
    float secondaryColor[3] = {0.95f, 0.95f, 0.95f};
    FormationId defaultFormation = FormationId::F433;
    TeamPlaystyle defaultStyle = TeamPlaystyle::Possession;
    std::vector<PlayerProfile> players;
};

struct LAINFUNSIMCORE_API PlayerRuntimeState {
    int playerId = 0;         // 0..10 Home, 11..21 Away
    TeamSide team = TeamSide::Home;
    int slotIndex = 0;        // 0 = GK, 1..10 outfield
    PlayerProfile profile;

    // Spatial kinematics
    Vec3 pos{0.0f, 0.0f, 0.0f};
    Vec3 vel{0.0f, 0.0f, 0.0f};
    float facingYaw = 0.0f;
    float desiredSteerYaw = 0.0f;
    float leanRoll = 0.0f;     // Visual CoM lateral lean (rad)
    float leanPitch = 0.0f;    // Visual CoM forward lean (rad)
    float kickLegSwing = 0.0f; // 0..1 transient leg swing visual pulse
    bool kickFootIsRight = true;

    // Physical & micro-control state
    float stamina = 1.0f;      // 0..1
    bool hasBall = false;
    float firstTouchLockTimer = 0.0f;
    float dribbleTouchCooldown = 0.0f;
    float knockOnCooldown = 0.0f;
    float lastSprintPressTimer = 99.0f;
    bool prevSprintHeld = false;

    bool isSprinting = false;
    bool isFinesseDribble = false;
    bool isShielding = false;
    bool isMatchUp = false;
    bool superCancelActive = false;

    float imbalanceTimer = 0.0f;
    Vec2 imbalanceVel{0.0f, 0.0f};

    float slideTackleTimer = 0.0f;
    Vec2 slideDir{1.0f, 0.0f};
    bool slideHitBall = false;
    float actionCooldown = 0.0f;
    float kickLockTimer = 0.0f;
    int lastInterceptCheckSeq = -1;

    // Charge state (regular vs stunning blue-violet vs finesse)
    ActionChargeType chargeType = ActionChargeType::None;
    float chargeTime = 0.0f;
    float chargePower = 0.0f;  // 0..1
    bool chargeIsStunning = false;
    bool chargeIsFinesse = false;
    Vec2 chargeAimDir{1.0f, 0.0f};

    // Discipline
    int yellowCards = 0;
    bool redCarded = false;

    // AI & tactical visualization metadata
    Vec2 formationAnchor{0.0f, 0.0f};
    Vec2 aiTargetPos{0.0f, 0.0f};
    bool isSecondManPress = false;
    bool isControlledByHuman = false;
    int humanControllerIndex = -1; // -1 AI, 0 P1, 1 P2

    // Goalkeeper specific runtime state (eFootball 2027 v6.2 realism)
    float gkReactionTimer = 0.0f;
    float gkDiveTimer = 0.0f;
    Vec3 gkDiveVel{0.0f, 0.0f, 0.0f};
    Vec3 gkInterceptPoint{0.0f, 0.0f, 0.0f};
    bool gkTrackingShot = false;
    bool gkSightOccluded = false;
    bool gkIsRushing = false;
    int gkTrackedShotId = -1;

    bool IsGoalkeeper() const { return slotIndex == 0; }
    bool IsActiveOnPitch() const { return !redCarded; }
};

LAINFUNSIMCORE_API const char* FormationToString(FormationId f);
LAINFUNSIMCORE_API const char* PlaystyleToString(TeamPlaystyle s);
LAINFUNSIMCORE_API const char* DifficultyToString(AIDifficulty d);
LAINFUNSIMCORE_API const char* RoleToString(PlayerRole r);

}  // namespace lainfun
