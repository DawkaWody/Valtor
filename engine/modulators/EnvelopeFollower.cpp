#include "engine/modulators/EnvelopeFollower.h"

#include "engine/dsp/Denormals.h"

#include <cmath>

namespace valtor::engine {

namespace {

float shareForMs(double sampleRate, float ms) noexcept {
    return static_cast<float>(1.0 - std::exp(-1000.0 / (sampleRate * ms)));
}

} // namespace

void EnvelopeFollower::setTimes(double sampleRate, float attackMs, float releaseMs) noexcept {
    attackShare = shareForMs(sampleRate, attackMs);
    releaseShare = shareForMs(sampleRate, releaseMs);
}

void EnvelopeFollower::listen(std::span<const float> guitar) noexcept {
    for (const float sample : guitar) {
        const float input = std::abs(sample);
        level += (input > level ? attackShare : releaseShare) * (input - level);
    }
    // A broken input must not silence the follower for ever.
    level = std::isfinite(level) ? withoutDenormals(level) : 0.0F;
}

} // namespace valtor::engine
