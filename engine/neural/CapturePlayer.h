#pragma once

#include "engine/dsp/OnePoleHighPass.h"
#include "engine/dsp/RateConverter.h"
#include "engine/neural/NeuralModel.h"

#include <array>
#include <cstddef>
#include <memory>
#include <span>

namespace valtor::engine {

/// Plays a capture at any sample rate, for one channel. Networks only sound
/// right at the rate they were trained at, so other rates are converted.
class CapturePlayer {
public:
    /// Returns nothing if the capture can't be built.
    [[nodiscard]] static std::unique_ptr<CapturePlayer> create(const Capture& capture);

    /// May allocate. Also resets the player.
    void prepare(double newSampleRate);

    void reset() noexcept;

    /// Audio thread. Accepts any number of samples.
    void process(std::span<float> samples) noexcept;

    /// The delay added by converting the rate. Exact, and zero for equal rates.
    [[nodiscard]] int latencySamples() const noexcept { return latency; }

private:
    CapturePlayer(std::unique_ptr<NeuralModel> modelToOwn, int captureRate);

    void processConverted(std::span<float> samples) noexcept;

    std::unique_ptr<NeuralModel> model;
    int modelRate;
    int sampleRate;
    int latency = 0;
    /// So many samples never become more than the model accepts at once.
    std::size_t chunkSize = NeuralModel::maximumBlockSize;
    RateConverter toModel;
    RateConverter fromModel;
    std::array<float, NeuralModel::maximumBlockSize> modelSamples{};
    /// Uneven distortion shifts the waveform away from zero.
    OnePoleHighPass dcFilter;
};

} // namespace valtor::engine
