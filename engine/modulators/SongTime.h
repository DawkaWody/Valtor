#pragma once

#include <optional>

namespace valtor::engine {

/// What modulators know about the music at the first sample of a block.
struct SongTime {
    static constexpr double usualTempo = 120.0;

    double beatsPerMinute = usualTempo;
    /// Quarter notes since the start of the song, or nothing while no song plays.
    /// Modulators then count on at the same tempo.
    std::optional<double> beat;
};

} // namespace valtor::engine
