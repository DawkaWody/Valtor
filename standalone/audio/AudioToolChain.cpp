#include "standalone/audio/AudioToolChain.h"

#include <algorithm>
#include <array>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr int maximumOutputs = 2;

} // namespace

AudioToolChain::AudioToolChain(
    juce::AudioIODeviceCallback& rigPlayer, std::vector<AudioTool*> audioTools
)
    : player(rigPlayer)
    , tools(std::move(audioTools)) {}

void AudioToolChain::audioDeviceIOCallbackWithContext(
    const float* const* inputs,
    int numInputs,
    float* const* outputs,
    int numOutputs,
    int numSamples,
    const juce::AudioIODeviceCallbackContext& context
) {
    jassert(numOutputs <= maximumOutputs);
    const int usedOutputs = std::min(numOutputs, maximumOutputs);
    const bool hasGuitar = numInputs > 0 && inputs[0] != nullptr;
    const int capacity = static_cast<int>(guitar.size());

    // Some drivers send more samples than they announced.
    for (int start = 0; start < numSamples && capacity > 0; start += capacity) {
        const int length = std::min(capacity, numSamples - start);
        const auto input = std::span{guitar}.first(static_cast<std::size_t>(length));
        if (hasGuitar) {
            std::copy_n(inputs[0] + start, length, input.begin());
        } else {
            std::ranges::fill(input, 0.0F);
        }
        std::array<float*, maximumOutputs> output{};
        for (int channel = 0; channel < usedOutputs; ++channel) {
            output.at(static_cast<std::size_t>(channel)) = outputs[channel] + start;
        }

        for (auto* tool : tools) {
            tool->beforeRig(input);
        }
        const std::array<const float*, 1> playerInput{input.data()};
        player.audioDeviceIOCallbackWithContext(
            playerInput.data(), 1, output.data(), usedOutputs, length, context
        );
        for (auto* tool : tools) {
            tool->afterRig(engine::AudioBlock{output.data(), usedOutputs, length});
        }
    }
}

void AudioToolChain::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    const int blockSize = device->getCurrentBufferSizeSamples();
    guitar.assign(static_cast<std::size_t>(std::max(blockSize, 1)), 0.0F);
    for (auto* tool : tools) {
        tool->prepare(device->getCurrentSampleRate(), std::max(blockSize, 1));
    }
    player.audioDeviceAboutToStart(device);
}

void AudioToolChain::audioDeviceStopped() {
    player.audioDeviceStopped();
}

} // namespace valtor::standalone
