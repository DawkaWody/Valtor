#include "engine/dsp/QualityFade.h"

#include <algorithm>

namespace valtor::engine {

namespace {

/// Long enough for the slowest part of an amp, whose supply recovers in 0.12 s.
constexpr double settlingSeconds = 0.15;
constexpr double fadeSeconds = 0.02;

} // namespace

void QualityFade::prepare(double sampleRate) noexcept {
    settlingLength = static_cast<int>(sampleRate * settlingSeconds);
    fadeLength = std::max(1, static_cast<int>(sampleRate * fadeSeconds));
    reset();
}

void QualityFade::reset() noexcept {
    current = next;
    samplesLeft = 0;
    hasPlayed = false;
}

bool QualityFade::start(Quality wanted) noexcept {
    if (wanted == next || samplesLeft > 0) {
        return false;
    }
    next = wanted;
    if (!hasPlayed) {
        current = wanted;
        return false;
    }
    samplesLeft = settlingLength + fadeLength;
    return true;
}

double QualityFade::advanceChange() noexcept {
    --samplesLeft;
    if (samplesLeft == 0) {
        current = next;
        return 1.0;
    }
    return std::max(0.0, 1.0 - static_cast<double>(samplesLeft) / fadeLength);
}

} // namespace valtor::engine
