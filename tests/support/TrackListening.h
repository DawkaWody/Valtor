#pragma once

#include "standalone/practice/BackingTrackPlayer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace valtor::tests {

/// Of the device that plays the backing track.
constexpr double deviceRate = 48000.0;
constexpr int blockSize = 128;

/// Waits until files are read. Fails instead of waiting forever.
inline standalone::BackingTrackPlayer::Status waitForFile(standalone::BackingTrackPlayer& player) {
    auto status = player.status();
    for (int i = 0; i < 10000; ++i) {
        if (status.opening == juce::File{} && status.loadedShare >= 1.0) {
            return status;
        }
        juce::Thread::sleep(1);
        status = player.status();
    }
    throw std::runtime_error{"The file was never read"};
}

/// What the player adds to a silent rig, on the left side.
inline std::vector<float> listen(standalone::BackingTrackPlayer& player, double seconds) {
    const int numBlocks = static_cast<int>(seconds * deviceRate / blockSize);
    std::vector<float> heard;
    std::array<float, blockSize> left{};
    std::array<float, blockSize> right{};
    const std::array<float*, 2> channels{left.data(), right.data()};
    for (int i = 0; i < numBlocks; ++i) {
        left.fill(0.0F);
        right.fill(0.0F);
        player.afterRig(engine::AudioBlock{channels.data(), 2, blockSize});
        heard.insert(heard.end(), left.begin(), left.end());
    }
    return heard;
}

inline float steepestStep(const std::vector<float>& samples) {
    float result = 0.0F;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        result = std::max(result, std::abs(samples[i] - samples[i - 1]));
    }
    return result;
}

inline float loudest(const std::vector<float>& samples) {
    float result = 0.0F;
    for (const float sample : samples) {
        result = std::max(result, std::abs(sample));
    }
    return result;
}

} // namespace valtor::tests
