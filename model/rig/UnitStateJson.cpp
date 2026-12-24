#include "model/rig/UnitStateJson.h"

namespace valtor::model {

namespace {

using Json = nlohmann::json;

constexpr auto unitIdKey = "id";
constexpr auto bypassedKey = "bypassed";
constexpr auto parametersKey = "parameters";
constexpr auto fileKey = "file";

Json toJsonObject(const UnitState& unit) {
    Json json{
        {unitIdKey, unit.unitId},
        {bypassedKey, unit.isBypassed},
        {parametersKey, unit.parameters},
    };
    if (!unit.file.empty()) {
        json[fileKey] = unit.file;
    }
    return json;
}

std::optional<UnitState> readUnit(const Json& json) {
    if (!json.is_object()) {
        return std::nullopt;
    }
    UnitState unit;
    if (const auto id = json.find(unitIdKey); id != json.end() && id->is_string()) {
        unit.unitId = id->get<std::string>();
    } else {
        return std::nullopt;
    }
    if (const auto bypassed = json.find(bypassedKey);
        bypassed != json.end() && bypassed->is_boolean()) {
        unit.isBypassed = bypassed->get<bool>();
    }
    if (const auto file = json.find(fileKey); file != json.end() && file->is_string()) {
        unit.file = file->get<std::string>();
    }
    if (const auto parameters = json.find(parametersKey);
        parameters != json.end() && parameters->is_object()) {
        for (const auto& [id, value] : parameters->items()) {
            if (value.is_number()) {
                unit.parameters[id] = value.get<float>();
            }
        }
    }
    return unit;
}

} // namespace

Json unitsToJson(const std::vector<UnitState>& units) {
    Json list = Json::array();
    for (const auto& unit : units) {
        list.push_back(toJsonObject(unit));
    }
    return list;
}

std::vector<UnitState> unitsFromJson(const Json& list) {
    std::vector<UnitState> units;
    if (!list.is_array()) {
        return units;
    }
    for (const auto& entry : list) {
        if (auto unit = readUnit(entry)) {
            units.push_back(std::move(*unit));
        }
    }
    return units;
}

} // namespace valtor::model
