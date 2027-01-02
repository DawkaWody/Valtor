#include "model/library/SavedAmp.h"

#include "engine/units/UnitRegistry.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <utility>

namespace valtor::model {

namespace {

using Json = nlohmann::json;

constexpr int currentFormatVersion = 1;
constexpr auto formatVersionKey = "formatVersion";
constexpr auto nameKey = "name";
constexpr auto unitKey = "unit";
constexpr auto parametersKey = "parameters";

bool hasSupportedVersion(const Json& json) {
    const auto version = json.find(formatVersionKey);
    return version != json.end() && version->is_number_integer() && *version >= 1 &&
           *version <= currentFormatVersion;
}

bool isSavableUnit(std::string_view id) {
    return std::ranges::any_of(engine::allUnitDescriptions(), [id](const auto* unit) {
        return unit->id == id && canBeSaved(*unit);
    });
}

} // namespace

bool canBeSaved(const engine::UnitDescription& unit) {
    return unit.category == engine::UnitCategory::amp &&
           std::ranges::any_of(unit.parameters, [](const auto& parameter) {
               return parameter.group == engine::ParameterGroup::components;
           });
}

SavedAmp savedAmpFrom(const UnitInfo& unit, std::string name) {
    SavedAmp amp{
        .name = std::move(name),
        .unitId = std::string{unit.description->id},
        .parameters = {},
    };
    const auto parameters = unit.description->parameters;
    for (std::size_t i = 0; i < std::min(parameters.size(), unit.parameters.size()); ++i) {
        amp.parameters.emplace(parameters[i].id, unit.parameters[i]);
    }
    return amp;
}

UnitState unitStateOf(const SavedAmp& amp) {
    return {.unitId = amp.unitId, .parameters = amp.parameters, .file = {}};
}

std::string toJson(const SavedAmp& amp) {
    const Json json{
        {formatVersionKey, currentFormatVersion},
        {nameKey, amp.name},
        {unitKey, amp.unitId},
        {parametersKey, amp.parameters},
    };
    return json.dump(2, ' ', false, Json::error_handler_t::replace);
}

std::optional<SavedAmp> savedAmpFromJson(std::string_view text) {
    const auto json = Json::parse(text, nullptr, false);
    if (!json.is_object() || !hasSupportedVersion(json)) {
        return std::nullopt;
    }
    const auto name = json.find(nameKey);
    const auto unit = json.find(unitKey);
    if (name == json.end() || !name->is_string() || unit == json.end() || !unit->is_string() ||
        !isSavableUnit(unit->get<std::string>())) {
        return std::nullopt;
    }
    SavedAmp amp{
        .name = name->get<std::string>(), .unitId = unit->get<std::string>(), .parameters = {}
    };
    if (const auto parameters = json.find(parametersKey);
        parameters != json.end() && parameters->is_object()) {
        for (const auto& [id, value] : parameters->items()) {
            if (value.is_number()) {
                amp.parameters[id] = value.get<float>();
            }
        }
    }
    return amp;
}

} // namespace valtor::model
