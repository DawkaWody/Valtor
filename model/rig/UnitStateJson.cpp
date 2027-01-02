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
constexpr auto laterScenesKey = "laterScenes";
constexpr auto scenesKey = "scenes";
constexpr auto sceneNameKey = "name";
constexpr auto selectedSceneKey = "selectedScene";
constexpr auto modulatorsKey = "modulators";
constexpr auto modulatorKindKey = "type";
constexpr auto modulationKey = "modulation";

/// Scenes and modulators are numbered from 1 in files, as the user sees them.
std::string numberOf(int position) {
    return std::to_string(position + 1);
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
    if (!unit.automation.empty()) {
        json[automationKey] = unit.automation;
    }
    for (const auto& [id, amounts] : unit.modulation) {
        for (const auto& [modulator, amount] : amounts) {
            json[modulationKey][id][numberOf(modulator)] = amount;
        }
    }
    for (const auto& [scene, settings] : unit.laterScenes) {
        json[laterScenesKey][numberOf(scene)] = {
            {bypassedKey, settings.isBypassed}, {parametersKey, settings.parameters}
        };
    }
    return json;
}

std::map<std::string, float, std::less<>> readParameters(const Json& json) {
    std::map<std::string, float, std::less<>> values;
    const auto parameters = json.find(parametersKey);
    if (parameters == json.end() || !parameters->is_object()) {
        return values;
    }
    for (const auto& [id, value] : parameters->items()) {
        if (value.is_number()) {
            values[id] = value.get<float>();
        }
    }
    return values;
}

SceneSettings readSettings(const Json& json) {
    SceneSettings settings;
    if (const auto bypassed = json.find(bypassedKey);
        bypassed != json.end() && bypassed->is_boolean()) {
        settings.isBypassed = bypassed->get<bool>();
    }
    settings.parameters = readParameters(json);
    return settings;
}

std::map<std::string, std::map<int, float>, std::less<>> readModulation(const Json& json) {
    std::map<std::string, std::map<int, float>, std::less<>> modulation;
    const auto knobs = json.find(modulationKey);
    if (knobs == json.end() || !knobs->is_object()) {
        return modulation;
    }
    for (const auto& [id, amounts] : knobs->items()) {
        if (!amounts.is_object()) {
            continue;
        }
        for (int modulator = 0; modulator < engine::numModulators; ++modulator) {
            const auto amount = amounts.find(numberOf(modulator));
            if (amount != amounts.end() && amount->is_number()) {
                modulation[id][modulator] = amount->get<float>();
            }
        }
    }
    return modulation;
}

std::map<int, SceneSettings> readLaterScenes(const Json& json) {
    std::map<int, SceneSettings> scenes;
    if (!json.is_object()) {
        return scenes;
    }
    for (int scene = 1; scene < engine::numScenes; ++scene) {
        const auto settings = json.find(numberOf(scene));
        if (settings != json.end() && settings->is_object()) {
            scenes.emplace(scene, readSettings(*settings));
        }
    }
    return scenes;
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
    auto firstScene = readSettings(json);
    unit.isBypassed = firstScene.isBypassed;
    unit.parameters = std::move(firstScene.parameters);
    if (const auto file = json.find(fileKey); file != json.end() && file->is_string()) {
        unit.file = file->get<std::string>();
    }
    if (const auto automation = json.find(automationKey);
        automation != json.end() && automation->is_object()) {
        for (const auto& [id, slot] : automation->items()) {
            if (slot.is_number_integer()) {
                unit.automation[id] = slot.get<int>();
            }
        }
    }
    unit.modulation = readModulation(json);
    if (const auto scenes = json.find(laterScenesKey); scenes != json.end()) {
        unit.laterScenes = readLaterScenes(*scenes);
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

Json toJsonObject(const SceneList& scenes) {
    Json json = Json::object();
    for (int scene = 0; scene < engine::numScenes; ++scene) {
        if (const auto& name = scenes.names[static_cast<std::size_t>(scene)]) {
            json[numberOf(scene)] = {{sceneNameKey, *name}};
        }
    }
    return json;
}

SceneList readScenes(const Json& json) {
    SceneList scenes;
    const auto list = json.find(scenesKey);
    if (list == json.end() || !list->is_object()) {
        return scenes;
    }
    for (int scene = 0; scene < engine::numScenes; ++scene) {
        const auto entry = list->find(numberOf(scene));
        if (entry == list->end() || !entry->is_object()) {
            continue;
        }
        const auto name = entry->find(sceneNameKey);
        const bool hasName = name != entry->end() && name->is_string();
        scenes.names[static_cast<std::size_t>(scene)] =
            hasName ? cleanSceneName(name->get<std::string>()) : std::string{};
    }
    if (const auto selected = json.find(selectedSceneKey);
        selected != json.end() && selected->is_number_integer() && *selected >= 1 &&
        *selected <= engine::numScenes) {
        const int scene = selected->get<int>() - 1;
        scenes.selected = scenes.isUsed(scene) ? scene : 0;
    }
    return scenes;
}

Json toJsonObject(const ModulatorList& modulators) {
    Json json = Json::object();
    for (int number = 0; number < engine::numModulators; ++number) {
        if (const auto& modulator = modulators[static_cast<std::size_t>(number)]) {
            json[numberOf(number)] = {
                {modulatorKindKey, modulator->kindId}, {parametersKey, modulator->parameters}
            };
        }
    }
    return json;
}

ModulatorList readModulators(const Json& json) {
    ModulatorList modulators;
    const auto list = json.find(modulatorsKey);
    if (list == json.end() || !list->is_object()) {
        return modulators;
    }
    for (int number = 0; number < engine::numModulators; ++number) {
        const auto entry = list->find(numberOf(number));
        if (entry == list->end() || !entry->is_object()) {
            continue;
        }
        const auto kind = entry->find(modulatorKindKey);
        if (kind != entry->end() && kind->is_string()) {
            modulators[static_cast<std::size_t>(number)] = {
                .kindId = kind->get<std::string>(), .parameters = readParameters(*entry)
            };
        }
    }
    return modulators;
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
    json[scenesKey] = toJsonObject(units.scenes);
    json[selectedSceneKey] = units.scenes.selected + 1;
    json[modulatorsKey] = toJsonObject(units.modulators);
}

RigUnits readUnits(const Json& json) {
    RigUnits units;
    units.start = readSeries(json, unitsKey);
    units.scenes = readScenes(json);
    units.modulators = readModulators(json);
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
