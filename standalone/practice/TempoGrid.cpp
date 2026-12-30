#include "standalone/practice/TempoGrid.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace valtor::standalone {

void TempoGrid::set(double sampleRate, double beatsPerMinute, int newBeatsPerBar) noexcept {
    const double tempo = std::clamp(beatsPerMinute, minimumTempo, maximumTempo);
    const int newLength = std::max(1, static_cast<int>(std::lround(60.0 * sampleRate / tempo)));
    if (newLength != beatLength && sampleInBeat > 0) {
        const auto scaled = static_cast<std::int64_t>(sampleInBeat) * newLength / beatLength;
        // Not back to zero, because this beat has already sounded.
        sampleInBeat = std::min(std::max(static_cast<int>(scaled), 1), newLength - 1);
    }
    beatLength = newLength;
    beatCount = std::clamp(newBeatsPerBar, 1, maximumBeatsPerBar);
    beat %= beatCount;
}

void TempoGrid::setPosition(int samplesIntoBar) noexcept {
    const int bar = samplesPerBar();
    const int wrapped = (samplesIntoBar % bar + bar) % bar;
    beat = wrapped / beatLength;
    sampleInBeat = wrapped % beatLength;
}

int TempoGrid::samplesToNextBar() const noexcept {
    const int current = position();
    return current == 0 ? 0 : samplesPerBar() - current;
}

void TempoGrid::advance() noexcept {
    if (++sampleInBeat == beatLength) {
        sampleInBeat = 0;
        beat = beat + 1 == beatCount ? 0 : beat + 1;
    }
}

} // namespace valtor::standalone
