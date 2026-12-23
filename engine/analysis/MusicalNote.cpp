#include "engine/analysis/MusicalNote.h"

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>

namespace valtor::engine {

namespace {

constexpr int notesPerOctave = 12;
constexpr std::array<std::string_view, notesPerOctave> noteNames{
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};
/// Octaves start at C, and this is the number of semitones from C0 to A4.
constexpr int a4Position = 57;

} // namespace

MusicalNote noteForFrequency(double frequency, double a4Frequency) noexcept {
    assert(frequency > 0.0 && a4Frequency > 0.0);
    const double semitones = notesPerOctave * std::log2(frequency / a4Frequency);
    const double nearest = std::round(semitones);
    const int position = static_cast<int>(nearest) + a4Position;
    const int octave = static_cast<int>(std::floor(static_cast<double>(position) / notesPerOctave));
    return {
        .name = noteNames[static_cast<std::size_t>(position - octave * notesPerOctave)],
        .octave = octave,
        .cents = static_cast<float>((semitones - nearest) * 100.0),
    };
}

} // namespace valtor::engine
