#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/DelayLine.h"
#include "engine/dsp/DelayTimeFade.h"
#include "engine/dsp/SmoothedValue.h"

#include <vector>

namespace valtor::engine {

/// Clean echoes that get darker with every repeat.
class DigitalDelayUnit final : public Unit {
public:
    enum Parameter : int { time, feedback, tone, mix };

    DigitalDelayUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    struct Channel {
        DelayLine line;
        float toneState = 0.0F;

        [[nodiscard]] float nextEcho(const DelayTimeFade& times, float toneShare) noexcept;
    };

    void updateTime() noexcept;
    void updateTone() noexcept;

    double sampleRate = 48000.0;
    float timeMs;
    float toneFrequency;

    DelayTimeFade delaySamples{1.0F};
    SmoothedValue feedbackGain;
    SmoothedValue toneAmount{1.0F};
    SmoothedValue mixAmount;
    std::vector<Channel> channels;
};

} // namespace valtor::engine
