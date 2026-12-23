#pragma once

#include "engine/core/AudioBlock.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace valtor::tests {

/// Audio memory for tests.
class TestAudio {
public:
    TestAudio(int numChannels, int numSamples, float value = 0.0F)
        : samples(
              static_cast<std::size_t>(numChannels),
              std::vector<float>(static_cast<std::size_t>(numSamples), value)
          )
        , sampleCount(numSamples) {
        for (auto& channel : samples) {
            pointers.push_back(channel.data());
        }
    }

    [[nodiscard]] engine::AudioBlock block() {
        return {pointers.data(), static_cast<int>(pointers.size()), sampleCount};
    }

    [[nodiscard]] std::vector<float>& channel(int index) {
        return samples[static_cast<std::size_t>(index)];
    }

    void fill(float value) {
        for (auto& channel : samples) {
            std::ranges::fill(channel, value);
        }
    }

    void fillWithSine(float frequency, float amplitude, double sampleRate) {
        for (auto& channel : samples) {
            for (std::size_t i = 0; i < channel.size(); ++i) {
                const auto phase = 2.0 * std::numbers::pi * frequency * static_cast<double>(i);
                channel[i] = amplitude * static_cast<float>(std::sin(phase / sampleRate));
            }
        }
    }

    [[nodiscard]] float peak() const {
        float result = 0.0F;
        for (const auto& channel : samples) {
            for (const float sample : channel) {
                result = std::max(result, std::abs(sample));
            }
        }
        return result;
    }

    [[nodiscard]] bool isFinite() const {
        return std::ranges::all_of(samples, [](const auto& channel) {
            return std::ranges::all_of(channel, [](float sample) { return std::isfinite(sample); });
        });
    }

private:
    std::vector<std::vector<float>> samples;
    std::vector<float*> pointers;
    int sampleCount;
};

} // namespace valtor::tests
