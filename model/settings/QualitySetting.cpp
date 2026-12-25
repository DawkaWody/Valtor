#include "model/settings/QualitySetting.h"

#include "model/library/TextFile.h"

#include <nlohmann/json.hpp>

#include <string>
#include <utility>

namespace valtor::model {

namespace {

using Json = nlohmann::json;
using engine::Quality;

constexpr int currentFormatVersion = 1;
constexpr auto formatVersionKey = "formatVersion";
constexpr auto playingKey = "playing";
constexpr auto exportKey = "export";
constexpr auto sameAsPlaying = "sameAsPlaying";

const char* nameOf(Quality quality) {
    switch (quality) {
    case Quality::eco:
        return "eco";
    case Quality::high:
        return "high";
    case Quality::normal:
        break;
    }
    return "normal";
}

struct Choices {
    Quality playing = Quality::normal;
    QualitySetting::ExportQuality exporting;
};

/// Returns nothing for a missing or unknown name.
std::optional<Quality> qualityAt(const Json& json, const char* key) {
    const auto value = json.find(key);
    if (value != json.end()) {
        for (const auto quality : engine::allQualities) {
            if (*value == nameOf(quality)) {
                return quality;
            }
        }
    }
    return std::nullopt;
}

Choices readChoices(const std::filesystem::path& file) {
    const auto text = readTextFile(file);
    const auto json = text ? Json::parse(*text, nullptr, false) : Json{};
    if (!json.is_object()) {
        return {};
    }
    return {
        .playing = qualityAt(json, playingKey).value_or(Quality::normal),
        .exporting = qualityAt(json, exportKey),
    };
}

bool writeChoices(const std::filesystem::path& file, const Choices& choices) {
    const Json json{
        {formatVersionKey, currentFormatVersion},
        {playingKey, nameOf(choices.playing)},
        {exportKey, choices.exporting ? nameOf(*choices.exporting) : sameAsPlaying},
    };
    return writeTextFile(file, json.dump(2));
}

} // namespace

QualitySetting::QualitySetting(std::filesystem::path settingFile)
    : file(std::move(settingFile)) {
    const auto choices = readChoices(file);
    playing.store(choices.playing);
    exporting.store(choices.exporting);
}

bool QualitySetting::chooseForPlaying(Quality quality) {
    playing.store(quality);
    auto choices = readChoices(file); // Another program may have saved since.
    choices.playing = quality;
    return writeChoices(file, choices);
}

bool QualitySetting::chooseForExport(ExportQuality quality) {
    exporting.store(quality);
    auto choices = readChoices(file);
    choices.exporting = quality;
    return writeChoices(file, choices);
}

} // namespace valtor::model
