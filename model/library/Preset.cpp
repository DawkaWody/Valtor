#include "model/library/Preset.h"

#include "model/rig/UnitStateJson.h"

namespace valtor::model {

namespace {

using Json = nlohmann::json;

// Version 2 added parallel paths and scenes, version 3 modulators.
constexpr int currentFormatVersion = 3;
constexpr auto formatVersionKey = "formatVersion";
constexpr auto nameKey = "name";
constexpr auto tagsKey = "tags";
constexpr auto unitsKey = "units";

bool hasSupportedVersion(const Json& json) {
    const auto version = json.find(formatVersionKey);
    return version != json.end() && version->is_number_integer() && *version >= 1 &&
           *version <= currentFormatVersion;
}

std::vector<std::string> readTags(const Json& json) {
    std::vector<std::string> tags;
    const auto list = json.find(tagsKey);
    if (list == json.end() || !list->is_array()) {
        return tags;
    }
    for (const auto& tag : *list) {
        if (tag.is_string()) {
            tags.push_back(tag.get<std::string>());
        }
    }
    return tags;
}

} // namespace

std::string toJson(const Preset& preset) {
    Json json{
        {formatVersionKey, currentFormatVersion},
        {nameKey, preset.name},
        {tagsKey, preset.tags},
    };
    writeUnits(json, preset.units);
    return json.dump(2, ' ', false, Json::error_handler_t::replace);
}

std::optional<Preset> presetFromJson(std::string_view text) {
    const auto json = Json::parse(text, nullptr, false);
    if (!json.is_object() || !hasSupportedVersion(json)) {
        return std::nullopt;
    }
    const auto name = json.find(nameKey);
    const auto units = json.find(unitsKey);
    if (name == json.end() || !name->is_string() || units == json.end() || !units->is_array()) {
        return std::nullopt;
    }
    return Preset{
        .name = name->get<std::string>(),
        .tags = readTags(json),
        .units = readUnits(json),
    };
}

} // namespace valtor::model
