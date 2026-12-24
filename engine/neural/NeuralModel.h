#pragma once

#include "engine/neural/CaptureFile.h"

#include <memory>
#include <span>

namespace nam {
class DSP;
}

namespace valtor::engine {

/// A network that plays a capture, for one channel at the capture's own rate.
class NeuralModel {
public:
    /// The most samples process() accepts at once.
    static constexpr int maximumBlockSize = 256;

    /// Builds a network and lets it settle, which can take some milliseconds.
    /// Returns nothing if the library refuses it.
    [[nodiscard]] static std::unique_ptr<NeuralModel> create(const Capture& capture);

    ~NeuralModel();
    NeuralModel(const NeuralModel&) = delete;
    NeuralModel& operator=(const NeuralModel&) = delete;
    NeuralModel(NeuralModel&&) = delete;
    NeuralModel& operator=(NeuralModel&&) = delete;

    /// Forgets earlier sound. An LSTM can't do that without allocating memory,
    /// but forgets by itself while it plays.
    void reset() noexcept;

    /// Audio thread. Silence results in silence, and the output is always finite.
    void process(std::span<float> samples) noexcept;

private:
    NeuralModel(std::unique_ptr<nam::DSP> networkToOwn, NetworkType networkType);

    void settle();

    std::unique_ptr<nam::DSP> network;
    NetworkType type;
    /// What the network plays when it hears nothing. Few return exactly zero.
    float restingOutput = 0.0F;
};

} // namespace valtor::engine
