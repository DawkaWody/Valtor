#include "model/session/Session.h"

#include "model/library/TextFile.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace valtor::model {

namespace {

using Json = nlohmann::json;

constexpr int currentFormatVersion = 1;
constexpr double longestTakeSeconds = 1.0e6;
constexpr double longestTrackSeconds = 1.0e6;
constexpr auto formatVersionKey = "formatVersion";
constexpr auto nameKey = "name";
constexpr auto tempoKey = "tempo";
constexpr auto notesKey = "notes";
constexpr auto backingTrackKey = "backingTrack";
constexpr auto fileKey = "file";
constexpr auto loopStartKey = "loopStartSeconds";
constexpr auto loopEndKey = "loopEndSeconds";
constexpr auto loopingKey = "isLooping";
constexpr auto speedKey = "speedPercent";
constexpr auto semitonesKey = "semitones";
constexpr auto volumeKey = "volumeDb";
constexpr auto takesKey = "takes";
constexpr auto folderKey = "folder";
constexpr auto recordedAtKey = "recordedAt";
constexpr auto lengthKey = "lengthSeconds";
constexpr auto ratingKey = "rating";

std::string textAt(const Json& json, const char* key) {
    const auto entry = json.find(key);
    return entry != json.end() && entry->is_string() ? entry->get<std::string>() : std::string{};
}

double
numberAt(const Json& json, const char* key, double defaultValue, double minimum, double maximum) {
    const auto entry = json.find(key);
    if (entry == json.end() || !entry->is_number()) {
        return defaultValue;
    }
    return std::clamp(entry->get<double>(), minimum, maximum);
}

int wholeNumberAt(const Json& json, const char* key, int defaultValue, int minimum, int maximum) {
    return static_cast<int>(std::lround(numberAt(json, key, defaultValue, minimum, maximum)));
}

bool flagAt(const Json& json, const char* key) {
    const auto entry = json.find(key);
    return entry != json.end() && entry->is_boolean() && entry->get<bool>();
}

Json jsonFor(const BackingTrack& track) {
    Json json{
        {fileKey, track.file},
        {loopStartKey, track.loopStartSeconds},
        {loopingKey, track.isLooping},
        {speedKey, track.speedPercent},
        {semitonesKey, track.semitones},
        {volumeKey, track.volumeDb},
    };
    if (track.loopEndSeconds) {
        json[loopEndKey] = *track.loopEndSeconds;
    }
    return json;
}

Json jsonFor(const Take& take) {
    return {
        {folderKey, take.folder},
        {nameKey, take.name},
        {recordedAtKey, take.recordedAt},
        {lengthKey, take.lengthSeconds},
        {ratingKey, take.rating},
    };
}

std::optional<Take> readTake(const Json& json) {
    if (!json.is_object()) {
        return std::nullopt;
    }
    // Takes can be deleted, so a folder must never lead out of the session.
    const auto folder = textAt(json, folderKey);
    if (folder.empty() || safeFileName(folder) != folder) {
        return std::nullopt;
    }
    const auto name = textAt(json, nameKey);
    return Take{
        .folder = folder,
        .name = name.empty() ? folder : name,
        .recordedAt = textAt(json, recordedAtKey),
        .lengthSeconds = numberAt(json, lengthKey, 0.0, 0.0, longestTakeSeconds),
        .rating = wholeNumberAt(json, ratingKey, 0, 0, Take::maximumRating),
    };
}

std::vector<Take> readTakes(const Json& json) {
    std::vector<Take> takes;
    const auto list = json.find(takesKey);
    if (list == json.end() || !list->is_array()) {
        return takes;
    }
    for (const auto& entry : *list) {
        auto take = readTake(entry);
        if (take && std::ranges::find(takes, take->folder, &Take::folder) == takes.end()) {
            takes.push_back(std::move(*take));
        }
    }
    return takes;
}

std::optional<BackingTrack> readBackingTrack(const Json& json) {
    const auto entry = json.find(backingTrackKey);
    if (entry == json.end() || !entry->is_object()) {
        return std::nullopt;
    }
    auto file = textAt(*entry, fileKey);
    if (file.empty()) {
        return std::nullopt;
    }
    using Track = BackingTrack;
    const double loopStart = numberAt(*entry, loopStartKey, 0.0, 0.0, longestTrackSeconds);
    // Without a number, or before the start, the end is that of the track.
    const double loopEnd = numberAt(*entry, loopEndKey, 0.0, 0.0, longestTrackSeconds);
    return Track{
        .file = std::move(file),
        .loopStartSeconds = loopStart,
        .loopEndSeconds = loopEnd > loopStart ? std::optional{loopEnd} : std::nullopt,
        .isLooping = flagAt(*entry, loopingKey),
        .speedPercent = wholeNumberAt(
            *entry, speedKey, Track::normalSpeed, Track::lowestSpeed, Track::highestSpeed
        ),
        .semitones =
            wholeNumberAt(*entry, semitonesKey, 0, -Track::largestShift, Track::largestShift),
        .volumeDb = numberAt(
            *entry, volumeKey, Track::defaultVolumeDb, Track::lowestVolumeDb, Track::highestVolumeDb
        ),
    };
}

/// The parsed text, if it is an object of a version that this one can read.
std::optional<Json> parse(std::string_view text) {
    auto json = Json::parse(text, nullptr, false);
    if (!json.is_object()) {
        return std::nullopt;
    }
    const auto version = json.find(formatVersionKey);
    const bool isSupported = version != json.end() && version->is_number_integer() &&
                             *version >= 1 && *version <= currentFormatVersion;
    return isSupported ? std::optional{std::move(json)} : std::nullopt;
}

std::string print(const Json& json) {
    return json.dump(2, ' ', false, Json::error_handler_t::replace);
}

} // namespace

std::string toJson(const Session& session) {
    Json json{
        {formatVersionKey, currentFormatVersion},
        {nameKey, session.name},
        {tempoKey, session.tempo},
        {notesKey, session.notes},
        {takesKey, Json::array()},
    };
    if (session.backingTrack) {
        json[backingTrackKey] = jsonFor(*session.backingTrack);
    }
    for (const auto& take : session.takes) {
        json[takesKey].push_back(jsonFor(take));
    }
    return print(json);
}

std::optional<Session> sessionFromJson(std::string_view text) {
    const auto json = parse(text);
    if (!json) {
        return std::nullopt;
    }
    return Session{
        .name = textAt(*json, nameKey),
        .tempo = numberAt(
            *json, tempoKey, Session::defaultTempo, Session::minimumTempo, Session::maximumTempo
        ),
        .notes = textAt(*json, notesKey),
        .backingTrack = readBackingTrack(*json),
        .takes = readTakes(*json),
    };
}

std::string toJson(const Take& take) {
    auto json = jsonFor(take);
    json[formatVersionKey] = currentFormatVersion;
    return print(json);
}

std::optional<Take> takeFromJson(std::string_view text) {
    const auto json = parse(text);
    return json ? readTake(*json) : std::nullopt;
}

} // namespace valtor::model
