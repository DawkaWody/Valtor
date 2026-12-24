#pragma once

#include "engine/cab/MicrophonePair.h"
#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "engine/dsp/Convolver.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
#include <optional>
#include <vector>

namespace valtor::engine {

/// The speaker cabinet of a small open-back combo, or an impulse response
/// chosen by the user. Two microphones can be moved in front of the speaker.
class OpenBackCabinetUnit final : public Unit {
public:
    /// The controls of a microphone, in the order of its parameters.
    enum class MicrophoneControl : int { on, kind, position, distance, level, pan, polarity };
    static constexpr int numMicrophoneControls = 7;

    enum Parameter : int {
        lowCut,
        highCut,
        level,
        firstMicrophone,
        linedUp = firstMicrophone + 2 * numMicrophoneControls,
    };

    [[nodiscard]] static constexpr int
    microphoneParameter(int microphone, MicrophoneControl control) noexcept {
        return firstMicrophone + microphone * numMicrophoneControls + static_cast<int>(control);
    }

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
    void setMicrophoneParameter(int index, float value) noexcept;
    void applyResponse(AudioBlock block) noexcept;
    void updateFilters() noexcept;
    void advanceFilters() noexcept;

    std::optional<Recording> userRecording;
    std::vector<Channel> channels;
    std::array<MicrophoneSettings, MicrophonePair::count> microphoneSettings;
    MicrophonePair microphones;
    /// A user's file already contains its microphone, which can't be moved.
    bool hasMicrophones = false;
    /// For how long both channels have received the same sound.
    std::size_t sameSamples = 0;
    double sampleRate = 48000.0;
    /// Smoothed as octaves above 1 Hz, so that sweeps sound even.
    SmoothedValue lowCutOctaves;
    SmoothedValue highCutOctaves;
    SmoothedValue gain{1.0F};
};

} // namespace valtor::engine
