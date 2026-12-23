#include "engine/core/SignalPath.h"

#include <algorithm>
#include <functional>

namespace valtor::engine {

namespace {

void mixInputToMono(AudioBlock block, int numInputChannels) noexcept {
    const auto mono = block.channel(0);
    if (numInputChannels == 0) {
        std::ranges::fill(mono, 0.0F);
        return;
    }
    if (numInputChannels == 1) {
        return;
    }
    for (int channel = 1; channel < numInputChannels; ++channel) {
        std::ranges::transform(mono, block.channel(channel), mono.begin(), std::plus<>{});
    }
    const float scale = 1.0F / static_cast<float>(numInputChannels);
    std::ranges::transform(mono, mono.begin(), [scale](float sample) { return sample * scale; });
}

} // namespace

void SignalPath::prepare(double sampleRate, int maximumBlockSize, int numOutputChannels) {
    inputLevel.prepare({sampleRate, maximumBlockSize, 1});
    outputLevel.prepare({sampleRate, maximumBlockSize, numOutputChannels});
}

void SignalPath::reset() noexcept {
    inputLevel.reset();
    outputLevel.reset();
}

void SignalPath::setInputLevel(float decibels) noexcept {
    inputLevel.setParameter(LevelUnit::level, decibels);
}

void SignalPath::setOutputLevel(float decibels) noexcept {
    outputLevel.setParameter(LevelUnit::level, decibels);
}

void SignalPath::process(AudioBlock block, int numInputChannels) noexcept {
    if (block.numChannels() == 0) {
        return;
    }

    mixInputToMono(block, numInputChannels);
    inputLevel.process(block.firstChannels(1));
    inputPeak.push(block.channel(0));

    for (int channel = 1; channel < block.numChannels(); ++channel) {
        std::ranges::copy(block.channel(0), block.channel(channel).begin());
    }

    outputLevel.process(block);
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        outputPeak.push(block.channel(channel));
    }
}

int SignalPath::latencySamples() const noexcept {
    return inputLevel.latencySamples() + outputLevel.latencySamples();
}

} // namespace valtor::engine
