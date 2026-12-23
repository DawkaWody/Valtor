#pragma once

#include <algorithm>
#include <cmath>

namespace valtor::engine {

/// Levels at or below this are treated as silence.
inline constexpr float silenceDb = -100.0F;

[[nodiscard]] inline float decibelsToGain(float decibels) noexcept {
    return decibels <= silenceDb ? 0.0F : std::pow(10.0F, decibels / 20.0F);
}

[[nodiscard]] inline float gainToDecibels(float gain) noexcept {
    return gain <= 0.0F ? silenceDb : std::max(silenceDb, 20.0F * std::log10(gain));
}

} // namespace valtor::engine
