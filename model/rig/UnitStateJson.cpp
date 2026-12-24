#include "model/rig/UnitStateJson.h"

#include <algorithm>
#include <utility>

namespace valtor::model {

namespace {

using Json = nlohmann::json;

constexpr auto unitIdKey = "id";
constexpr auto bypassedKey = "bypassed";
constexpr auto parametersKey = "parameters";
constexpr auto fileKey = "file";
constexpr auto automationKey = "automation";
constexpr auto unitsKey = "units";
constexpr auto splitsKey = "splits";
constexpr auto pathsKey = "paths";
constexpr auto mixKey = "mix";
constexpr auto afterKey = "after";

Json toJsonObject(const UnitState& unit) {
    Json json{
        {unitIdKey, unit.unitId},
        {bypassedKey, unit.isBypassed},
        {parametersKey, unit.parameters},
    };
    if (!unit.file.empty()) {
        json[fileKey] = unit.file;
    }
    if (!unit.automation.empty()) {
        json[automationKey] = unit.automation;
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
    if (const auto automation = json.find(automationKey);
        automation != json.end() && automation->is_object()) {
        for (const auto& [id, slot] : automation->items()) {
            if (slot.is_number_integer()) {
                unit.automation[id] = slot.get<int>();
            }
        }
    }
    return unit;
}

Json seriesToJson(const std::vector<UnitState>& units) {
    Json list = Json::array();
    for (const auto& unit : units) {
        list.push_back(toJsonObject(unit));
    }
    return list;
}

std::vector<UnitState> readSeries(const Json& json, const char* key) {
    std::vector<UnitState> units;
    const auto list = json.find(key);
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

engine::Split<UnitState> readSplit(const Json& json) {
    engine::Split<UnitState> split;
    split.after = readSeries(json, afterKey);
    const auto paths = json.find(pathsKey);
    if (paths == json.end() || !paths->is_array()) {
        return split;
    }
    for (std::size_t i = 0; i < std::min(paths->size(), split.paths.size()); ++i) {
        const auto& path = (*paths)[i];
        if (!path.is_object()) {
            continue;
        }
        split.paths[i].units = readSeries(path, unitsKey);
        if (const auto mix = path.find(mixKey); mix != path.end()) {
            split.paths[i].mix = readUnit(*mix).value_or(UnitState{});
        }
    }
    return split;
}

} // namespace

void writeUnits(Json& json, const RigUnits& units) {
    Json splits = Json::array();
    for (const auto& split : units.splits) {
        Json paths = Json::array();
        for (const auto& path : split.paths) {
            paths.push_back(
                {{unitsKey, seriesToJson(path.units)}, {mixKey, toJsonObject(path.mix)}}
            );
        }
        splits.push_back({{pathsKey, std::move(paths)}, {afterKey, seriesToJson(split.after)}});
    }
    json[unitsKey] = seriesToJson(units.start);
    json[splitsKey] = std::move(splits);
}

RigUnits readUnits(const Json& json) {
    RigUnits units;
    units.start = readSeries(json, unitsKey);
    const auto splits = json.find(splitsKey);
    if (splits == json.end() || !splits->is_array()) {
        return units;
    }
    for (const auto& split : *splits) {
        if (split.is_object()) {
            units.splits.push_back(readSplit(split));
        }
    }
    return units;
}

} // namespace valtor::model
