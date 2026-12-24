#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "tests/support/TestAudio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace valtor::tests {

inline constexpr int playbackBlockSize = 64;

/// Sends long audio through a unit in small blocks, as the app does. The
/// callback runs before each block and receives its first sample position.
template <typename Callback>
void playInBlocks(engine::Unit& unit, TestAudio& audio, Callback beforeBlock) {
    const auto whole = audio.block();
    for (int start = 0; start < whole.numSamples(); start += playbackBlockSize) {
        beforeBlock(start);
        std::array<float*, 2> pointers{};
        for (int channel = 0; channel < whole.numChannels(); ++channel) {
            pointers[static_cast<std::size_t>(channel)] = whole.channel(channel).data() + start;
        }
        const int length = std::min(playbackBlockSize, whole.numSamples() - start);
        unit.process({pointers.data(), whole.numChannels(), length});
    }
}

inline void playInBlocks(engine::Unit& unit, TestAudio& audio) {
    playInBlocks(unit, audio, [](int /*start*/) {});
}

[[nodiscard]] inline std::span<const float>
section(const std::vector<float>& samples, double startSeconds, double endSeconds, double rate) {
    const auto start = static_cast<std::size_t>(startSeconds * rate);
    const auto end = static_cast<std::size_t>(endSeconds * rate);
    return std::span{samples}.subspan(start, end - start);
}

[[nodiscard]] inline double rmsDb(std::span<const float> samples) {
    double sum = 1e-30;
    for (const float sample : samples) {
        sum += static_cast<double>(sample) * sample;
    }
    return 10.0 * std::log10(sum / static_cast<double>(samples.size()));
}

/// The loudest sound above a frequency. A low note stays far below it, while
/// clicks and zipper noise stand out. Skips the start, where the filter settles.
[[nodiscard]] inline float
peakAbove(std::span<const float> samples, double frequency, double sampleRate) {
    std::array<engine::Biquad, 4> filters;
    for (auto& filter : filters) {
        filter.setCoefficients(engine::BiquadCoefficients::highPass(sampleRate, frequency, 0.7));
    }
    const auto settled = static_cast<std::size_t>(sampleRate * 0.02);
    double peak = 0.0;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        double value = samples[i];
        for (auto& filter : filters) {
            value = filter.process(value);
        }
        if (i >= settled) {
            peak = std::max(peak, std::abs(value));
        }
    }
    return static_cast<float>(peak);
}

} // namespace valtor::tests
