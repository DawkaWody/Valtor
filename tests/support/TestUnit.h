#pragma once

#include "engine/core/Unit.h"

#include <array>

namespace valtor::tests {

/// Multiplies by its gain. The stereo version also flips the second channel, so
/// that stereo handling is visible.
class TestUnit final : public engine::Unit {
public:
    enum Parameter : int { gain };

    explicit TestUnit(bool shouldMakeStereo = false)
        : isStereo(shouldMakeStereo) {}

    [[nodiscard]] const engine::UnitDescription& description() const noexcept override {
        static constexpr std::array parameters{engine::ParameterDescription{
            .id = "gain",
            .name = "Gain",
            .unitOfMeasure = "",
            .minimum = 0.0F,
            .maximum = 10.0F,
            .defaultValue = 1.0F,
        }};
        static constexpr engine::UnitDescription mono{
            .id = "test.mono",
            .name = "Mono",
            .category = engine::UnitCategory::utility,
            .soundHint = "",
            .circuitHint = "",
            .tags = {},
            .parameters = parameters,
        };
        static constexpr engine::UnitDescription stereo{
            .id = "test.stereo",
            .name = "Stereo",
            .category = engine::UnitCategory::utility,
            .soundHint = "",
            .circuitHint = "",
            .tags = {},
            .parameters = parameters,
            .makesStereo = true,
        };
        return isStereo ? stereo : mono;
    }

    void prepare(const engine::ProcessSpec& /*spec*/) override {}

    void reset() noexcept override { ++resetCount; }

    void setParameter(int /*index*/, float value) noexcept override { currentGain = value; }

    void setQuality(engine::Quality newQuality) noexcept override { quality = newQuality; }

    void process(engine::AudioBlock block) noexcept override {
        ++processCount;
        lastChannelCount = block.numChannels();
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            for (float& sample : block.channel(channel)) {
                sample *= currentGain;
            }
        }
        if (isStereo && block.numChannels() > 1) {
            for (float& sample : block.channel(1)) {
                sample = -sample;
            }
        }
    }

    int resetCount = 0;
    int processCount = 0;
    int lastChannelCount = 0;
    engine::Quality quality = engine::Quality::normal;

private:
    bool isStereo;
    float currentGain = 1.0F;
};

} // namespace valtor::tests
