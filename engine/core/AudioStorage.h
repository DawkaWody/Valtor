#pragma once

#include "engine/core/AudioBlock.h"

#include <cassert>
#include <cstddef>
#include <vector>

namespace valtor::engine {

/// Audio memory of its own, for sound that can't be processed in place.
class AudioStorage {
public:
    AudioStorage() = default;
    ~AudioStorage() = default;
    AudioStorage(const AudioStorage&) = delete; // The pointers would lead to the original.
    AudioStorage& operator=(const AudioStorage&) = delete;
    AudioStorage(AudioStorage&&) = default;
    AudioStorage& operator=(AudioStorage&&) = default;

    /// Allocates memory for blocks up to this size.
    void prepare(int numChannels, int maximumBlockSize) {
        capacity = maximumBlockSize;
        samples.assign(
            static_cast<std::size_t>(numChannels) * static_cast<std::size_t>(maximumBlockSize), 0.0F
        );
        channels.clear();
        for (int channel = 0; channel < numChannels; ++channel) {
            const auto offset =
                static_cast<std::size_t>(channel) * static_cast<std::size_t>(maximumBlockSize);
            channels.push_back(samples.data() + offset);
        }
    }

    [[nodiscard]] AudioBlock block(int numChannels, int numSamples) const noexcept {
        assert(numChannels <= static_cast<int>(channels.size()) && numSamples <= capacity);
        return {channels.data(), numChannels, numSamples};
    }

private:
    // Moving a vector keeps its memory in place, so the pointers stay valid.
    std::vector<float> samples;
    std::vector<float*> channels;
    int capacity = 0;
};

} // namespace valtor::engine
