#include "engine/dsp/DelayLine.h"

#include <bit>

namespace valtor::engine {

void DelayLine::prepare(int maximumDelaySamples) {
    const auto size = std::bit_ceil(static_cast<std::size_t>(maximumDelaySamples));
    samples.assign(size, 0.0F);
    mask = size - 1;
    writePosition = 0;
    reset();
}

float DelayLine::readBetween(int delaySamples, float fraction) const noexcept {
    // Third-order Hermite interpolation, see O. Niemitalo, "Polynomial
    // Interpolators for High-Quality Resampling of Oversampled Audio" (2001).
    // It loses far less treble than a straight line between two samples.
    const float before = read(delaySamples - 1);
    const float left = read(delaySamples);
    const float right = read(delaySamples + 1);
    const float after = read(delaySamples + 2);

    const float slope = 0.5F * (right - before);
    const float square = before - 2.5F * left + 2.0F * right - 0.5F * after;
    const float cube = 0.5F * (after - before) + 1.5F * (left - right);
    return ((cube * fraction + square) * fraction + slope) * fraction + left;
}

} // namespace valtor::engine
