#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "engine/dsp/DelayLine.h"
#include "engine/dsp/LowFrequencyOscillator.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
#include <vector>

namespace valtor::engine {

/// Adds a slightly detuned copy of the guitar. In stereo, the copies of the two
/// sides move against each other, which makes the sound wide.
class AnalogChorusUnit final : public Unit {
public:
    enum Parameter : int { rate, depth, mix };

    AnalogChorusUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    struct Channel {
        /// Low cut, then two halves of a steep treble cut.
        std::array<Biquad, 3> filters;
        DelayLine line;

        [[nodiscard]] float filter(float input) noexcept;
        [[nodiscard]] float read(double delaySamples) const noexcept;
    };

    void setMix(float percent) noexcept;

    double samplesPerMs = 48.0;
    LowFrequencyOscillator oscillator;
    SmoothedValue swingMs;
    SmoothedValue dryGain{1.0F};
    SmoothedValue wetGain{0.0F};
    std::vector<Channel> channels;
};

} // namespace valtor::engine
