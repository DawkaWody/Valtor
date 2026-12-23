#pragma once

#include <string_view>

namespace valtor::engine {

/// The nearest note of the equal-tempered scale. A4 is note A in octave 4.
struct MusicalNote {
    std::string_view name;
    int octave;
    /// How far the sound is above the note: from -50 to 50.
    float cents;
};

/// The frequency must be above 0. A4 is the reference pitch in hertz.
[[nodiscard]] MusicalNote noteForFrequency(double frequency, double a4Frequency = 440.0) noexcept;

} // namespace valtor::engine
