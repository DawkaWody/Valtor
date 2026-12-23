#include "model/rig/RigState.h"

#include "engine/units/utility/LevelUnit.h"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace valtor::model {

namespace {

using Json = nlohmann::json;

// Version 2 added the list of units.
constexpr int currentFormatVersion = 2;
constexpr auto formatVersionKey = "formatVersion";
constexpr auto inputLevelKey = "inputLevelDb";
constexpr auto outputLevelKey = "outputLevelDb";
constexpr auto unitsKey = "units";
constexpr auto unitIdKey = "id";
constexpr auto bypassedKey = "bypassed";
constexpr auto parametersKey = "parameters";
constexpr auto fileKey = "file";

float readLevel(const Json& json, const char* key) {
    const auto& range = engine::LevelUnit::staticDescription().parameters[engine::LevelUnit::level];
    const auto entry = json.find(key);
    if (entry == json.end() || !entry->is_number()) {
        return range.defaultValue;
    }
    return std::clamp(entry->get<float>(), range.minimum, range.maximum);
}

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

std::vector<UnitState> readUnits(const Json& json) {
    std::vector<UnitState> units;
    const auto list = json.find(unitsKey);
    if (list == json.end() || !list->is_array()) {
        return units;
    }
    for (const auto& entry : *list) {
        if (auto unit = readUnit(entry)) {
            units.push_back(std::move(*unit));
        }
    }
    return units;
}

bool hasSupportedVersion(const Json& json) {
    const auto version = json.find(formatVersionKey);
    if (version == json.end() || !version->is_number_integer()) {
        return false;
    }
    const auto number = version->get<int>();
    return number >= 1 && number <= currentFormatVersion;
}

} // namespace

std::string toJson(const RigState& state) {
    Json units = Json::array();
    for (const auto& unit : state.units) {
        units.push_back(toJsonObject(unit));
    }
    const Json json{
        {formatVersionKey, currentFormatVersion},
        {inputLevelKey, state.inputLevelDb},
        {outputLevelKey, state.outputLevelDb},
        {unitsKey, std::move(units)},
    };
    return json.dump(2, ' ', false, Json::error_handler_t::replace);
}

std::optional<RigState> rigStateFromJson(std::string_view text) {
    const auto json = Json::parse(text, nullptr, false);
    if (!json.is_object() || !hasSupportedVersion(json)) {
        return std::nullopt;
    }
    return RigState{
        .inputLevelDb = readLevel(json, inputLevelKey),
        .outputLevelDb = readLevel(json, outputLevelKey),
        .units = readUnits(json),
    };
}

} // namespace valtor::model
