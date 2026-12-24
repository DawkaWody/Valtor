#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "engine/dsp/Convolver.h"
#include "engine/dsp/SmoothedValue.h"

#include <optional>
#include <vector>

namespace valtor::engine {

/// The speaker cabinet of a small open-back combo, or an impulse response
/// chosen by the user.
class OpenBackCabinetUnit final : public Unit {
public:
    enum Parameter : int { lowCut, highCut, level };

    OpenBackCabinetUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    /// Of a stereo file, only the left channel is used.
    [[nodiscard]] bool loadFile(const std::filesystem::path& file) override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    struct Recording {
        double sampleRate;
        std::vector<float> samples;
    };

    struct Channel {
        Convolver convolver;
        Biquad lowCutFilter;
        Biquad highCutFilter;
    };

    [[nodiscard]] static Recording makeBuiltInRecording();
    void updateFilters() noexcept;
    void advanceFilters() noexcept;

    std::optional<Recording> userRecording;
    std::vector<Channel> channels;
    double sampleRate = 48000.0;
    /// Smoothed as octaves above 1 Hz, so that sweeps sound even.
    SmoothedValue lowCutOctaves;
    SmoothedValue highCutOctaves;
    SmoothedValue gain{1.0F};
};

} // namespace valtor::engine
