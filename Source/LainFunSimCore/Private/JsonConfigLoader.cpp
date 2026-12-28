#include "LainFunSimCore/JsonConfigLoader.h"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <variant>

namespace lainfun {

namespace {

struct JsonValue {
    using Object = std::map<std::string, JsonValue>;
    using Array = std::vector<JsonValue>;
    std::variant<std::nullptr_t, bool, double, std::string, Array, Object> data;

    bool IsObject() const { return std::holds_alternative<Object>(data); }
    bool IsArray() const { return std::holds_alternative<Array>(data); }
    bool IsNumber() const { return std::holds_alternative<double>(data); }
    bool IsString() const { return std::holds_alternative<std::string>(data); }

    const Object& AsObject() const { return std::get<Object>(data); }
    const Array& AsArray() const { return std::get<Array>(data); }
    double AsNumber(double fallback = 0.0) const {
        return IsNumber() ? std::get<double>(data) : fallback;
    }
    std::string AsString(const std::string& fallback = "") const {
        return IsString() ? std::get<std::string>(data) : fallback;
    }

    const JsonValue* Find(const std::string& key) const {
        if (!IsObject()) return nullptr;
        const auto& obj = AsObject();
        auto it = obj.find(key);
        return (it != obj.end()) ? &it->second : nullptr;
    }
};

class MiniJsonParser {
public:
    explicit MiniJsonParser(const std::string& src) : src_(src) {}

    bool Parse(JsonValue& out, std::string* err) {
        SkipWs();
        if (!ParseValue(out, err)) return false;
        SkipWs();
        if (pos_ != src_.size()) {
            if (err) *err = "Unexpected trailing characters in JSON";
            return false;
        }
        return true;
    }

private:
    const std::string& src_;
    size_t pos_ = 0;

    void SkipWs() {
        while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_]))) {
            ++pos_;
        }
    }

    bool MatchChar(char c) {
        SkipWs();
        if (pos_ < src_.size() && src_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool ParseValue(JsonValue& out, std::string* err) {
        SkipWs();
        if (pos_ >= src_.size()) {
            if (err) *err = "Unexpected end of JSON";
            return false;
        }
        const char c = src_[pos_];
        if (c == '{') return ParseObject(out, err);
        if (c == '[') return ParseArray(out, err);
        if (c == '"') {
            std::string s;
            if (!ParseString(s, err)) return false;
            out.data = std::move(s);
            return true;
        }
        if (c == 't' && src_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out.data = true;
            return true;
        }
        if (c == 'f' && src_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out.data = false;
            return true;
        }
        if (c == 'n' && src_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            out.data = nullptr;
            return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return ParseNumber(out, err);
        }
        if (err) *err = std::string("Unexpected JSON token: ") + c;
        return false;
    }

    bool ParseString(std::string& out, std::string* err) {
        if (!MatchChar('"')) {
            if (err) *err = "Expected '\"'";
            return false;
        }
        out.clear();
        while (pos_ < src_.size()) {
            const char c = src_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= src_.size()) {
                    if (err) *err = "Unterminated escape";
                    return false;
                }
                const char e = src_[pos_++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        if (err) *err = "Unterminated JSON string";
        return false;
    }

    bool ParseNumber(JsonValue& out, std::string* err) {
        const char* start = src_.c_str() + pos_;
        char* endPtr = nullptr;
        const double v = std::strtod(start, &endPtr);
        if (endPtr == start) {
            if (err) *err = "Invalid JSON number";
            return false;
        }
        pos_ = static_cast<size_t>(endPtr - src_.c_str());
        out.data = v;
        return true;
    }

    bool ParseArray(JsonValue& out, std::string* err) {
        if (!MatchChar('[')) return false;
        JsonValue::Array arr;
        if (MatchChar(']')) {
            out.data = std::move(arr);
            return true;
        }
        while (true) {
            JsonValue elem;
            if (!ParseValue(elem, err)) return false;
            arr.push_back(std::move(elem));
            if (MatchChar(']')) break;
            if (!MatchChar(',')) {
                if (err) *err = "Expected ',' or ']' in JSON array";
                return false;
            }
        }
        out.data = std::move(arr);
        return true;
    }

    bool ParseObject(JsonValue& out, std::string* err) {
        if (!MatchChar('{')) return false;
        JsonValue::Object obj;
        if (MatchChar('}')) {
            out.data = std::move(obj);
            return true;
        }
        while (true) {
            std::string key;
            if (!ParseString(key, err)) return false;
            if (!MatchChar(':')) {
                if (err) *err = "Expected ':' in JSON object";
                return false;
            }
            JsonValue val;
            if (!ParseValue(val, err)) return false;
            obj[std::move(key)] = std::move(val);
            if (MatchChar('}')) break;
            if (!MatchChar(',')) {
                if (err) *err = "Expected ',' or '}' in JSON object";
                return false;
            }
        }
        out.data = std::move(obj);
        return true;
    }
};

void ReadFloat(const JsonValue& root, const char* key, float& target) {
    if (const JsonValue* v = root.Find(key); v && v->IsNumber()) {
        target = static_cast<float>(v->AsNumber());
    }
}

int ReadInt(const JsonValue& obj, const char* key, int fallback) {
    if (const JsonValue* v = obj.Find(key); v && v->IsNumber()) {
        return static_cast<int>(v->AsNumber() + 0.5);
    }
    return fallback;
}

FormationId ParseFormation(const std::string& s) {
    if (s == "4-2-3-1") return FormationId::F4231;
    if (s == "3-5-2") return FormationId::F352;
    return FormationId::F433;
}

TeamPlaystyle ParseStyle(const std::string& s) {
    if (s == "quick_counter" || s == "Quick Counter") return TeamPlaystyle::QuickCounter;
    if (s == "high_press" || s == "High Press") return TeamPlaystyle::HighPress;
    return TeamPlaystyle::Possession;
}

PlayerRole ParseRole(const std::string& s) {
    if (s == "GK") return PlayerRole::GK;
    if (s == "CB") return PlayerRole::CB;
    if (s == "LB") return PlayerRole::LB;
    if (s == "RB") return PlayerRole::RB;
    if (s == "DMF") return PlayerRole::DMF;
    if (s == "AMF") return PlayerRole::AMF;
    if (s == "LMF") return PlayerRole::LMF;
    if (s == "RMF") return PlayerRole::RMF;
    if (s == "LWF") return PlayerRole::LWF;
    if (s == "RWF") return PlayerRole::RWF;
    if (s == "CF") return PlayerRole::CF;
    return PlayerRole::CMF;
}

PlayerArchetype ParseArchetype(const std::string& s) {
    if (s == "sweeper_keeper") return PlayerArchetype::SweeperKeeper;
    if (s == "defensive_keeper") return PlayerArchetype::DefensiveKeeper;
    if (s == "build_up_cb") return PlayerArchetype::BuildUpCB;
    if (s == "destroyer") return PlayerArchetype::Destroyer;
    if (s == "attacking_fullback") return PlayerArchetype::AttackingFullback;
    if (s == "defensive_fullback") return PlayerArchetype::DefensiveFullback;
    if (s == "anchor_man") return PlayerArchetype::AnchorMan;
    if (s == "orchestrator") return PlayerArchetype::Orchestrator;
    if (s == "creative_playmaker") return PlayerArchetype::CreativePlaymaker;
    if (s == "hole_player") return PlayerArchetype::HolePlayer;
    if (s == "prolific_winger") return PlayerArchetype::ProlificWinger;
    if (s == "goal_poacher") return PlayerArchetype::GoalPoacher;
    if (s == "deep_lying_forward") return PlayerArchetype::DeepLyingForward;
    return PlayerArchetype::BoxToBox;
}

bool ReadFileToString(const std::string& filePath, std::string& out, std::string* outError) {
    std::ifstream ifs(filePath, std::ios::in | std::ios::binary);
    if (!ifs.is_open()) {
        if (outError) *outError = "Failed to open file: " + filePath;
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    out = ss.str();
    return true;
}

}  // namespace

bool JsonConfigLoader::LoadPhysicsConfigFromFile(const std::string& filePath, PhysicsConfig& outConfig, std::string* outError) {
    std::string text;
    if (!ReadFileToString(filePath, text, outError)) return false;
    return LoadPhysicsConfigFromString(text, outConfig, outError);
}

bool JsonConfigLoader::LoadPhysicsConfigFromString(const std::string& jsonText, PhysicsConfig& outConfig, std::string* outError) {
    JsonValue root;
    MiniJsonParser parser(jsonText);
    if (!parser.Parse(root, outError) || !root.IsObject()) {
        if (outError && outError->empty()) *outError = "Physics config root must be JSON object";
        return false;
    }

    outConfig = PhysicsConfig::MakeDefault();
    ReadFloat(root, "pitch_length", outConfig.pitchLength);
    ReadFloat(root, "pitch_width", outConfig.pitchWidth);
    ReadFloat(root, "goal_width", outConfig.goalWidth);
    ReadFloat(root, "goal_height", outConfig.goalHeight);
    ReadFloat(root, "goal_depth", outConfig.goalDepth);
    ReadFloat(root, "penalty_area_length", outConfig.penaltyAreaLength);
    ReadFloat(root, "penalty_area_width", outConfig.penaltyAreaWidth);
    ReadFloat(root, "goal_area_length", outConfig.goalAreaLength);
    ReadFloat(root, "goal_area_width", outConfig.goalAreaWidth);
    ReadFloat(root, "ball_radius", outConfig.ballRadius);
    ReadFloat(root, "ball_mass", outConfig.ballMass);
    ReadFloat(root, "gravity", outConfig.gravity);
    ReadFloat(root, "air_drag_coeff", outConfig.airDragCoeff);
    ReadFloat(root, "magnus_coeff", outConfig.magnusCoeff);
    ReadFloat(root, "turf_restitution", outConfig.turfRestitution);
    ReadFloat(root, "turf_rolling_friction", outConfig.turfRollingFriction);
    ReadFloat(root, "turf_spin_grip", outConfig.turfSpinGrip);
    ReadFloat(root, "spin_decay_air", outConfig.spinDecayAir);
    ReadFloat(root, "spin_decay_ground", outConfig.spinDecayGround);
    ReadFloat(root, "base_max_sprint_speed", outConfig.baseMaxSprintSpeed);
    ReadFloat(root, "base_dribble_speed_ratio", outConfig.baseDribbleSpeedRatio);
    ReadFloat(root, "finesse_dribble_speed_ratio", outConfig.finesseDribbleSpeedRatio);
    ReadFloat(root, "knock_on_impulse_speed", outConfig.knockOnImpulseSpeed);
    ReadFloat(root, "base_acceleration", outConfig.baseAcceleration);
    ReadFloat(root, "base_deceleration", outConfig.baseDeceleration);
    ReadFloat(root, "turn_rate_low_speed_deg", outConfig.turnRateLowSpeedDeg);
    ReadFloat(root, "turn_rate_high_speed_deg", outConfig.turnRateHighSpeedDeg);
    ReadFloat(root, "keyboard_steer_smooth_rate", outConfig.keyboardSteerSmoothRate);
    ReadFloat(root, "first_touch_base_bounce", outConfig.firstTouchBaseBounce);
    ReadFloat(root, "first_touch_speed_factor", outConfig.firstTouchSpeedFactor);
    ReadFloat(root, "stamina_sprint_drain_per_sec", outConfig.staminaSprintDrainPerSec);
    ReadFloat(root, "stamina_press_drain_per_sec", outConfig.staminaPressDrainPerSec);
    ReadFloat(root, "stamina_recovery_per_sec", outConfig.staminaRecoveryPerSec);
    ReadFloat(root, "pa2_assist_cone_deg", outConfig.pa2AssistConeDeg);
    ReadFloat(root, "pa2_direction_weight", outConfig.pa2DirectionWeight);
    ReadFloat(root, "pa2_safety_weight", outConfig.pa2SafetyWeight);
    ReadFloat(root, "stunning_charge_time_multiplier", outConfig.stunningChargeTimeMultiplier);
    ReadFloat(root, "stunning_speed_multiplier", outConfig.stunningSpeedMultiplier);
    ReadFloat(root, "stunning_dip_spin", outConfig.stunningDipSpin);
    ReadFloat(root, "finesse_shot_side_spin", outConfig.finesseShotSideSpin);
    ReadFloat(root, "dynamic_volley_min_height", outConfig.dynamicVolleyMinHeight);
    ReadFloat(root, "dynamic_volley_max_height", outConfig.dynamicVolleyMaxHeight);
    ReadFloat(root, "dynamic_volley_power_bonus", outConfig.dynamicVolleyPowerBonus);
    ReadFloat(root, "matchup_cone_half_angle_deg", outConfig.matchUpConeHalfAngleDeg);
    ReadFloat(root, "matchup_intercept_radius", outConfig.matchUpInterceptRadius);
    ReadFloat(root, "matchup_jockey_speed_ratio", outConfig.matchUpJockeySpeedRatio);
    ReadFloat(root, "shielding_strength_bonus", outConfig.shieldingStrengthBonus);
    ReadFloat(root, "shoulder_contest_range", outConfig.shoulderContestRange);
    ReadFloat(root, "imbalance_duration_sec", outConfig.imbalanceDurationSec);
    ReadFloat(root, "slide_tackle_speed", outConfig.slideTackleSpeed);
    ReadFloat(root, "slide_tackle_duration_sec", outConfig.slideTackleDurationSec);
    ReadFloat(root, "gk_base_reaction_delay_sec", outConfig.gkBaseReactionDelaySec);
    ReadFloat(root, "gk_occlusion_extra_delay_sec", outConfig.gkOcclusionExtraDelaySec);
    ReadFloat(root, "gk_close_range_distance", outConfig.gkCloseRangeDistance);
    ReadFloat(root, "gk_close_range_anticipation_damp", outConfig.gkCloseRangeAnticipationDamp);
    ReadFloat(root, "gk_max_dive_speed", outConfig.gkMaxDiveSpeed);
    ReadFloat(root, "gk_catch_speed_threshold", outConfig.gkCatchSpeedThreshold);
    ReadFloat(root, "gk_rebound_power_factor", outConfig.gkReboundPowerFactor);
    ReadFloat(root, "gk_rush_speed", outConfig.gkRushSpeed);
    ReadFloat(root, "offside_trap_push_meters", outConfig.offsideTrapPushMeters);
    ReadFloat(root, "offside_trap_duration_sec", outConfig.offsideTrapDurationSec);
    ReadFloat(root, "default_half_duration_real_sec", outConfig.defaultHalfDurationRealSec);
    return true;
}

bool JsonConfigLoader::LoadTeamsFromFile(const std::string& filePath, std::vector<TeamProfile>& outTeams, std::string* outError) {
    std::string text;
    if (!ReadFileToString(filePath, text, outError)) return false;
    return LoadTeamsFromString(text, outTeams, outError);
}

bool JsonConfigLoader::LoadTeamsFromString(const std::string& jsonText, std::vector<TeamProfile>& outTeams, std::string* outError) {
    JsonValue root;
    MiniJsonParser parser(jsonText);
    if (!parser.Parse(root, outError) || !root.IsObject()) {
        if (outError && outError->empty()) *outError = "Teams config root must be JSON object";
        return false;
    }

    const JsonValue* teamsVal = root.Find("teams");
    if (!teamsVal || !teamsVal->IsArray()) {
        if (outError) *outError = "Missing 'teams' array in teams JSON";
        return false;
    }

    outTeams.clear();
    for (const JsonValue& tVal : teamsVal->AsArray()) {
        if (!tVal.IsObject()) continue;
        TeamProfile team;
        if (auto* v = tVal.Find("id")) team.id = v->AsString("team");
        if (auto* v = tVal.Find("name")) team.name = v->AsString("Club FC");
        if (auto* v = tVal.Find("short_name")) team.shortName = v->AsString("CLB");
        if (auto* v = tVal.Find("default_formation")) team.defaultFormation = ParseFormation(v->AsString("4-3-3"));
        if (auto* v = tVal.Find("default_style")) team.defaultStyle = ParseStyle(v->AsString("possession"));

        if (auto* c = tVal.Find("primary_color"); c && c->IsArray() && c->AsArray().size() >= 3) {
            for (int i = 0; i < 3; ++i) team.primaryColor[i] = static_cast<float>(c->AsArray()[i].AsNumber(0.5));
        }
        if (auto* c = tVal.Find("secondary_color"); c && c->IsArray() && c->AsArray().size() >= 3) {
            for (int i = 0; i < 3; ++i) team.secondaryColor[i] = static_cast<float>(c->AsArray()[i].AsNumber(0.9));
        }

        if (auto* playersVal = tVal.Find("players"); playersVal && playersVal->IsArray()) {
            for (const JsonValue& pVal : playersVal->AsArray()) {
                if (!pVal.IsObject()) continue;
                PlayerProfile p;
                if (auto* v = pVal.Find("name")) p.name = v->AsString("Player");
                p.number = ReadInt(pVal, "number", 10);
                if (auto* v = pVal.Find("role")) p.role = ParseRole(v->AsString("CMF"));
                if (auto* v = pVal.Find("archetype")) p.archetype = ParseArchetype(v->AsString("box_to_box"));
                if (auto* v = pVal.Find("foot")) p.foot = (v->AsString("R") == "L") ? PreferredFoot::Left : PreferredFoot::Right;
                if (auto* v = pVal.Find("height")) p.height = static_cast<float>(v->AsNumber(1.80));
                if (auto* v = pVal.Find("weight")) p.weight = static_cast<float>(v->AsNumber(75.0));

                p.attrs.speed = ReadInt(pVal, "speed", 78);
                p.attrs.accel = ReadInt(pVal, "accel", 78);
                p.attrs.ballControl = ReadInt(pVal, "ball_control", 78);
                p.attrs.tightPossession = ReadInt(pVal, "tight_possession", 78);
                p.attrs.lowPass = ReadInt(pVal, "low_pass", 78);
                p.attrs.loftedPass = ReadInt(pVal, "lofted_pass", 75);
                p.attrs.finishing = ReadInt(pVal, "finishing", 72);
                p.attrs.curl = ReadInt(pVal, "curl", 74);
                p.attrs.physical = ReadInt(pVal, "physical", 76);
                p.attrs.balance = ReadInt(pVal, "balance", 78);
                p.attrs.defAwareness = ReadInt(pVal, "def_awareness", 70);
                p.attrs.tackling = ReadInt(pVal, "tackling", 70);
                p.attrs.gkReflex = ReadInt(pVal, "gk_reflex", 40);
                p.attrs.stamina = ReadInt(pVal, "stamina", 82);
                team.players.push_back(std::move(p));
            }
        }
        if (team.players.size() >= 11) {
            outTeams.push_back(std::move(team));
        }
    }

    if (outTeams.empty()) {
        if (outError) *outError = "No valid 11-player teams found in JSON";
        return false;
    }
    return true;
}

std::vector<TeamProfile> JsonConfigLoader::MakeBuiltInTeams() {
    auto makeClub = [](const std::string& id, const std::string& name, const std::string& shortName,
                       float r, float g, float b, FormationId form, TeamPlaystyle style,
                       int paceBoost, int techBoost, int defBoost) {
        TeamProfile t;
        t.id = id;
        t.name = name;
        t.shortName = shortName;
        t.primaryColor[0] = r; t.primaryColor[1] = g; t.primaryColor[2] = b;
        t.secondaryColor[0] = 0.95f; t.secondaryColor[1] = 0.95f; t.secondaryColor[2] = 0.96f;
        t.defaultFormation = form;
        t.defaultStyle = style;

        const PlayerRole roles[11] = {
            PlayerRole::GK, PlayerRole::RB, PlayerRole::CB, PlayerRole::CB, PlayerRole::LB,
            PlayerRole::DMF, PlayerRole::CMF, PlayerRole::AMF, PlayerRole::RWF, PlayerRole::CF, PlayerRole::LWF
        };
        const PlayerArchetype archs[11] = {
            PlayerArchetype::SweeperKeeper, PlayerArchetype::AttackingFullback, PlayerArchetype::BuildUpCB,
            PlayerArchetype::Destroyer, PlayerArchetype::AttackingFullback, PlayerArchetype::AnchorMan,
            PlayerArchetype::Orchestrator, PlayerArchetype::HolePlayer, PlayerArchetype::ProlificWinger,
            PlayerArchetype::GoalPoacher, PlayerArchetype::ProlificWinger
        };
        const int numbers[11] = {1, 2, 4, 5, 3, 6, 8, 10, 7, 9, 11};

        for (int i = 0; i < 11; ++i) {
            PlayerProfile p;
            p.name = shortName + "_" + std::to_string(numbers[i]);
            p.number = numbers[i];
            p.role = roles[i];
            p.archetype = archs[i];
            p.foot = (i == 4 || i == 8) ? PreferredFoot::Left : PreferredFoot::Right;
            p.attrs.speed = ClampInt((i == 0 ? 58 : 82) + paceBoost, 50, 97);
            p.attrs.accel = ClampInt((i == 0 ? 60 : 83) + paceBoost, 50, 97);
            p.attrs.ballControl = ClampInt((i == 0 ? 70 : 84) + techBoost, 55, 96);
            p.attrs.tightPossession = ClampInt((i == 0 ? 66 : 83) + techBoost, 55, 96);
            p.attrs.lowPass = ClampInt((i == 0 ? 78 : 84) + techBoost, 60, 96);
            p.attrs.loftedPass = ClampInt((i == 0 ? 80 : 82) + techBoost, 60, 95);
            p.attrs.finishing = ClampInt((i >= 7 ? 86 : 62) + techBoost / 2, 35, 95);
            p.attrs.curl = ClampInt((i >= 6 ? 84 : 68) + techBoost / 2, 50, 94);
            p.attrs.physical = ClampInt((i <= 5 ? 84 : 76) + defBoost / 2, 60, 94);
            p.attrs.balance = ClampInt(82 + techBoost / 2, 65, 94);
            p.attrs.defAwareness = ClampInt((i >= 1 && i <= 5 ? 85 : 64) + defBoost, 48, 94);
            p.attrs.tackling = ClampInt((i >= 1 && i <= 5 ? 85 : 60) + defBoost, 45, 94);
            p.attrs.gkReflex = (i == 0) ? 89 : 40;
            p.attrs.stamina = ClampInt(86 + defBoost / 2, 72, 96);
            t.players.push_back(std::move(p));
        }
        return t;
    };

    return {
        makeClub("aurelia_fc", "Aurelia FC", "AUR", 0.11f, 0.36f, 0.84f, FormationId::F433, TeamPlaystyle::Possession, 0, 6, 0),
        makeClub("nordstern_press", "Nordstern Press", "NRD", 0.85f, 0.14f, 0.18f, FormationId::F4231, TeamPlaystyle::HighPress, 4, 2, 6),
        makeClub("veloce_counter", "Veloce Counter", "VEL", 0.06f, 0.54f, 0.36f, FormationId::F352, TeamPlaystyle::QuickCounter, 6, 1, 3),
        makeClub("valoria_united", "Valoria United", "VAL", 0.94f, 0.94f, 0.96f, FormationId::F433, TeamPlaystyle::QuickCounter, 5, 4, 2)
    };
}

}  // namespace lainfun
