#pragma once

#include "engine/dsp/DelayLine.h"

#include <array>

namespace valtor::engine {

/// Smears clicks into dense noise without colouring the overall sound.
///
/// A chain of allpass filters, see M. R. Schroeder, "Natural Sounding
/// Artificial Reverberation" (J. Audio Eng. Soc. 10(3), 1962).
class AllpassDiffuser {
public:
    static constexpr std::size_t numStages = 4;
    using StageTimes = std::array<double, numStages>;

    void prepare(double sampleRate, const StageTimes& stageMs);
    void reset() noexcept;
    [[nodiscard]] float process(float input) noexcept;

private:
    struct Stage {
        DelayLine line;
        int delaySamples = 1;
    };

    std::array<Stage, numStages> stages;
};

} // namespace valtor::engine
