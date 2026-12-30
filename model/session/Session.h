#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::model {

/// One recording. Its sound and rig are files in a folder of their own.
struct Take {
    static constexpr int maximumRating = 5;

    /// The name of its folder inside the session's folder. Never changes.
    std::string folder{};
    std::string name{};
    /// ISO 8601, for example 2026-12-30T18:05:00+01:00.
    std::string recordedAt{};
    double lengthSeconds = 0.0;
    /// From 1 to 5, or 0 without a rating.
    int rating = 0;

    bool operator==(const Take&) const = default;
};

/// Music to play along with.
struct BackingTrack {
    // The limits of the player as well.
    static constexpr double lowestVolumeDb = -40.0;
    static constexpr double highestVolumeDb = 6.0;
    static constexpr double defaultVolumeDb = -6.0;
    static constexpr int normalSpeed = 100;
    static constexpr int lowestSpeed = 50;
    static constexpr int highestSpeed = 150;
    static constexpr int largestShift = 12;

    /// In UTF-8. A path that isn't absolute starts in the session's folder.
    std::string file{};
    double loopStartSeconds = 0.0;
    /// Nothing means the end of the track.
    std::optional<double> loopEndSeconds{};
    bool isLooping = false;
    int speedPercent = normalSpeed;
    int semitones = 0;
    double volumeDb = defaultVolumeDb;

    bool operator==(const BackingTrack&) const = default;
};

/// What belongs to one piece of music.
struct Session {
    /// The same limits as the metronome, which plays this tempo.
    static constexpr double minimumTempo = 30.0;
    static constexpr double maximumTempo = 300.0;
    static constexpr double defaultTempo = 120.0;

    std::string name{};
    /// In beats per minute.
    double tempo = defaultTempo;
    std::string notes{};
    std::optional<BackingTrack> backingTrack{};
    std::vector<Take> takes{};

    bool operator==(const Session&) const = default;
};

[[nodiscard]] std::string toJson(const Session& session);

/// Reads a saved session. Missing values get their default, values out of range are
/// clamped, and takes whose folder can't belong to the session are left out. Returns
/// nothing if the text is damaged or was written by a newer, incompatible version.
[[nodiscard]] std::optional<Session> sessionFromJson(std::string_view text);

/// The same for a single take, which describes a recording in progress.
[[nodiscard]] std::string toJson(const Take& take);
[[nodiscard]] std::optional<Take> takeFromJson(std::string_view text);

} // namespace valtor::model
