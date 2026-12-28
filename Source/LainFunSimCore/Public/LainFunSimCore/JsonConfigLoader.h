#pragma once

#include "LainFunSimCore/PhysicsConfig.h"
#include "LainFunSimCore/PlayerTypes.h"
#include "LainFunSimCore/SimCoreExport.h"

#include <string>
#include <vector>

namespace lainfun {

class LAINFUNSIMCORE_API JsonConfigLoader {
public:
    static bool LoadPhysicsConfigFromFile(const std::string& filePath, PhysicsConfig& outConfig, std::string* outError = nullptr);
    static bool LoadPhysicsConfigFromString(const std::string& jsonText, PhysicsConfig& outConfig, std::string* outError = nullptr);

    static bool LoadTeamsFromFile(const std::string& filePath, std::vector<TeamProfile>& outTeams, std::string* outError = nullptr);
    static bool LoadTeamsFromString(const std::string& jsonText, std::vector<TeamProfile>& outTeams, std::string* outError = nullptr);

    // Built-in fallback roster in case external Data/teams.json cannot be located
    static std::vector<TeamProfile> MakeBuiltInTeams();
};

}  // namespace lainfun
