#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerTypes.h"

namespace lainfun {

PhysicsConfig PhysicsConfig::MakeDefault() {
    return PhysicsConfig{};
}

const char* FormationToString(FormationId f) {
    switch (f) {
        case FormationId::F433: return "4-3-3";
        case FormationId::F4231: return "4-2-3-1";
        case FormationId::F352: return "3-5-2";
    }
    return "4-3-3";
}

const char* PlaystyleToString(TeamPlaystyle s) {
    switch (s) {
        case TeamPlaystyle::Possession: return "Possession";
        case TeamPlaystyle::QuickCounter: return "Quick Counter";
        case TeamPlaystyle::HighPress: return "High Press";
    }
    return "Possession";
}

const char* DifficultyToString(AIDifficulty d) {
    switch (d) {
        case AIDifficulty::Beginner: return "Beginner";
        case AIDifficulty::Standard: return "Standard";
        case AIDifficulty::Superstar: return "Superstar";
    }
    return "Standard";
}

const char* RoleToString(PlayerRole r) {
    switch (r) {
        case PlayerRole::GK: return "GK";
        case PlayerRole::CB: return "CB";
        case PlayerRole::LB: return "LB";
        case PlayerRole::RB: return "RB";
        case PlayerRole::DMF: return "DMF";
        case PlayerRole::CMF: return "CMF";
        case PlayerRole::AMF: return "AMF";
        case PlayerRole::LMF: return "LMF";
        case PlayerRole::RMF: return "RMF";
        case PlayerRole::LWF: return "LWF";
        case PlayerRole::RWF: return "RWF";
        case PlayerRole::CF: return "CF";
    }
    return "CMF";
}

}  // namespace lainfun
