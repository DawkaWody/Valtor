#pragma once

#include <cassert>
#include <cstddef>
#include <span>

namespace valtor::engine {

/// A view of audio channels owned by someone else. Cheap to copy.
class AudioBlock {
public:
    AudioBlock(float* const* channelData, int channelCount, int sampleCount) noexcept
        : channels(channelData)
        , channelTotal(channelCount)
        , sampleTotal(sampleCount) {}

    [[nodiscard]] int numChannels() const noexcept { return channelTotal; }

    [[nodiscard]] int numSamples() const noexcept { return sampleTotal; }

    [[nodiscard]] std::span<float> channel(int index) const noexcept {
        assert(index >= 0 && index < channelTotal);
        return {channels[index] + firstSample, static_cast<std::size_t>(sampleTotal)};
    }

    /// The same audio, limited to the first channels.
    [[nodiscard]] AudioBlock firstChannels(int count) const noexcept {
        assert(count >= 0 && count <= channelTotal);
        return {channels, count, sampleTotal, firstSample};
    }

    /// A part of the same audio.
    [[nodiscard]] AudioBlock section(int start, int length) const noexcept {
        assert(start >= 0 && length >= 0 && start + length <= sampleTotal);
        return {channels, channelTotal, length, firstSample + start};
    }

private:
    AudioBlock(float* const* channelData, int channelCount, int sampleCount, int start) noexcept
        : channels(channelData)
        , channelTotal(channelCount)
        , sampleTotal(sampleCount)
        , firstSample(start) {}

    float* const* channels;
    int channelTotal;
    int sampleTotal;
    int firstSample = 0;
};

} // namespace valtor::engine
