#pragma once

#include <array>
#include <cstddef>

namespace valtor::engine {

/// How much processor time units may spend on a cleaner sound.
enum class Quality { eco, normal, high };

inline constexpr std::array allQualities{Quality::eco, Quality::normal, Quality::high};
inline constexpr std::size_t numQualities = allQualities.size();

/// How many times the sample rate circuits that distort run at.
[[nodiscard]] constexpr int oversamplingFactor(Quality quality) noexcept {
    switch (quality) {
    case Quality::eco:
        return 2;
    case Quality::high:
        return 8;
    case Quality::normal:
        break;
    }
    return 4;
}

} // namespace valtor::engine
