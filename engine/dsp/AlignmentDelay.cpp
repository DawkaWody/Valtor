#include "engine/dsp/AlignmentDelay.h"

#include <cassert>
#include <cstddef>

namespace valtor::engine {

void AlignmentDelay::prepare(int numChannels, int delayInSamples) {
    assert(delayInSamples >= 0);
    delaySamples = delayInSamples;
    lines.assign(static_cast<std::size_t>(numChannels), DelayLine{});
    for (auto& line : lines) {
        if (delaySamples > 0) {
            line.prepare(delaySamples);
        }
    }
}

void AlignmentDelay::process(AudioBlock block) noexcept {
    if (delaySamples == 0) {
        return;
    }
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        auto& line = lines[static_cast<std::size_t>(channel)];
        for (float& sample : block.channel(channel)) {
            const float delayed = line.read(delaySamples);
            line.push(sample);
            sample = delayed;
        }
    }
}

} // namespace valtor::engine
