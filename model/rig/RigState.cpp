#include "model/rig/RigState.h"

#include "engine/units/utility/LevelUnit.h"
#include "model/rig/UnitStateJson.h"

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

float readLevel(const Json& json, const char* key) {
    const auto& range = engine::LevelUnit::staticDescription().parameters[engine::LevelUnit::level];
    const auto entry = json.find(key);
    if (entry == json.end() || !entry->is_number()) {
        return range.defaultValue;
    }
    return std::clamp(entry->get<float>(), range.minimum, range.maximum);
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
    const Json json{
        {formatVersionKey, currentFormatVersion},
        {inputLevelKey, state.inputLevelDb},
        {outputLevelKey, state.outputLevelDb},
        {unitsKey, unitsToJson(state.units)},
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
        .units = unitsFromJson(json.value(unitsKey, Json::array())),
    };
}

} // namespace valtor::model
