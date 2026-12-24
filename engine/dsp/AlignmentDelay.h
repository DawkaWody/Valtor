#pragma once

#include "engine/core/AudioBlock.h"
#include "engine/dsp/DelayLine.h"

#include <vector>

namespace valtor::engine {

/// Holds sound back by a fixed number of samples, so that it arrives together
/// with sound that took longer.
class AlignmentDelay {
public:
    void prepare(int numChannels, int delayInSamples);

    void process(AudioBlock block) noexcept;

private:
    std::vector<DelayLine> lines;
    int delaySamples = 0;
};

} // namespace valtor::engine
