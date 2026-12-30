#pragma once

#include "engine/core/AudioBlock.h"

#include <array>

namespace valtor::standalone {

/// One sample for the left and one for the right.
using StereoFrame = std::array<float, 2>;

/// Mono sound is the same on both sides.
[[nodiscard]] inline StereoFrame frameAt(engine::AudioBlock audio, std::size_t sample) noexcept {
    if (audio.numChannels() == 0) {
        return {};
    }
    const float left = audio.channel(0)[sample];
    return {left, audio.numChannels() > 1 ? audio.channel(1)[sample] : left};
}

/// Between the first frame at 0 and the second at 1.
[[nodiscard]] inline StereoFrame
blend(const StereoFrame& first, const StereoFrame& second, float amount) noexcept {
    return {
        first[0] + amount * (second[0] - first[0]),
        first[1] + amount * (second[1] - first[1]),
    };
}

} // namespace valtor::standalone
