#pragma once

#include <algorithm>

namespace valtor::engine {

/// Factors for the untouched and the processed sound.
struct DryWetGains {
    float dry;
    float wet;
};

/// Turns a mix knob from 0 to 1 into gains. The dry sound keeps its full level
/// up to the middle, so adding some effect doesn't make the guitar quieter.
[[nodiscard]] constexpr DryWetGains dryWetGains(float mix) noexcept {
    return {.dry = std::min(1.0F, 2.0F * (1.0F - mix)), .wet = std::min(1.0F, 2.0F * mix)};
}

} // namespace valtor::engine
