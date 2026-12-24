#pragma once

#include <cmath>

namespace valtor::engine {

/// How a potentiometer with an audio taper turns its position (0 to 1) into
/// resistance (0 to 1). Halfway it reaches the given share, which must be below 0.5.
[[nodiscard]] inline double audioTaper(double position, double shareAtHalfway) noexcept {
    const double base = (1.0 - shareAtHalfway) / shareAtHalfway;
    return (std::pow(base, 2.0 * position) - 1.0) / (base * base - 1.0);
}

} // namespace valtor::engine
