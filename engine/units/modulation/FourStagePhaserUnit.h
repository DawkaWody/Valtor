#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/LowFrequencyOscillator.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
#include <vector>

namespace valtor::engine {

/// Moves two notches up and down through the sound. All channels move together.
class FourStagePhaserUnit final : public Unit {
public:
    enum Parameter : int { rate, depth, resonance };

    FourStagePhaserUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    /// The settings that all channels share for one sample.
    struct Settings {
        double lowPassShare;
        double feedback;
        double feedbackLowCut;
        double outputGain;
    };

    struct Channel {
        std::array<double, 4> stages{};
        double feedbackLows = 0.0;

        [[nodiscard]] double process(double input, const Settings& settings) noexcept;
        void removeDenormals() noexcept;
    };

    [[nodiscard]] Settings nextSettings() noexcept;

    double sampleRate = 48000.0;
    double feedbackLowCut = 0.0;
    LowFrequencyOscillator oscillator;
    SmoothedValue swingOctaves;
    SmoothedValue feedbackGain{0.0F};
    std::vector<Channel> channels;
};

} // namespace valtor::engine
