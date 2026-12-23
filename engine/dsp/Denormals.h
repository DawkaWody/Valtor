#pragma once

#include <cmath>

namespace valtor::engine {

/// Replaces values below -300 dB by zero. Without this, fading feedback ends in
/// denormal numbers, which many processors handle very slowly.
[[nodiscard]] inline float withoutDenormals(float value) noexcept {
    return std::abs(value) < 1e-15F ? 0.0F : value;
}

[[nodiscard]] inline double withoutDenormals(double value) noexcept {
    return std::abs(value) < 1e-15 ? 0.0 : value;
}

} // namespace valtor::engine
