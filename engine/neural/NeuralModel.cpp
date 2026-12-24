#include "engine/neural/NeuralModel.h"

#include <nlohmann/json.hpp>

#include <NAM/dsp.h>
#include <NAM/lstm.h>
#include <NAM/model_config.h>
#include <NAM/wavenet/model.h>
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <exception>
#include <utility>

namespace valtor::engine {

namespace {

/// Far above any useful level, and low enough for every calculation.
constexpr float largestSample = 64.0F;

float limited(float sample) noexcept {
    return std::isfinite(sample) ? std::clamp(sample, -largestSample, largestSample) : 0.0F;
}

/// Calls the functions for each type directly. The library's own list of types
/// is empty when it is linked statically.
std::unique_ptr<nam::DSP> buildNetwork(const Capture& capture) {
    const auto shape = nlohmann::json::parse(capture.shape);
    const double sampleRate = capture.sampleRate;
    const auto config = capture.type == NetworkType::waveNet
                            ? nam::wavenet::create_config(shape, sampleRate)
                            : nam::lstm::create_config(shape, sampleRate);
    return config->create(capture.weights, sampleRate);
}

} // namespace

std::unique_ptr<NeuralModel> NeuralModel::create(const Capture& capture) {
    try {
        std::unique_ptr<NeuralModel> model{
            new NeuralModel{buildNetwork(capture), capture.type} // The constructor is private.
        };
        model->network->Reset(capture.sampleRate, maximumBlockSize);
        model->settle();
        return model;
    } catch (const std::exception&) {
        return nullptr;
    }
}

NeuralModel::NeuralModel(std::unique_ptr<nam::DSP> networkToOwn, NetworkType networkType)
    : network(std::move(networkToOwn))
    , type(networkType) {}

NeuralModel::~NeuralModel() = default;

void NeuralModel::settle() {
    std::array<float, maximumBlockSize> silence{};
    process(silence);
    restingOutput = silence.back();
    reset();
}

void NeuralModel::reset() noexcept {
    if (type == NetworkType::waveNet) {
        network->prewarm(); // Copies the state kept from the first time.
    }
}

// The library's functions aren't noexcept, but only throw for networks that
// were refused before they were built.
void NeuralModel::process(std::span<float> samples) noexcept {
    assert(samples.size() <= maximumBlockSize);
    if (samples.empty()) {
        return;
    }
    for (float& sample : samples) {
        sample = limited(sample);
    }
    float* channel = samples.data();
    network->process(&channel, &channel, static_cast<int>(samples.size()));
    for (float& sample : samples) {
        sample = limited(sample - restingOutput);
    }
}

} // namespace valtor::engine
