#pragma once

#include "standalone/practice/Looper.h"
#include "standalone/practice/Metronome.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TestAudio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

namespace valtor::tests {

/// Runs looper and metronome around a rig that changes nothing.
class PracticeRig {
public:
    explicit PracticeRig(double sampleRate = 48000.0, int maximumBlock = 64)
        : blockSize(maximumBlock) {
        looper.prepare(sampleRate, maximumBlock);
        metronome.prepare(sampleRate, maximumBlock);
    }

    /// Returns what is heard on the left, without the clicks.
    std::vector<float> play(std::span<const float> guitar) {
        std::vector<float> heard(guitar.begin(), guitar.end());
        std::vector<float> right = heard;
        std::vector<float> dry = heard;
        std::vector<float> clickSound(heard.size());
        const AllocationGuard guard;
        for (std::size_t start = 0; start < heard.size();) {
            const auto length = std::min(static_cast<std::size_t>(blockSize), heard.size() - start);
            const std::array<float*, 2> channels{&heard[start], &right[start]};
            const engine::AudioBlock block{channels.data(), 2, static_cast<int>(length)};
            const std::array<float*, 1> clickChannel{&clickSound[start]};
            looper.beforeRig(std::span{dry}.subspan(start, length));
            looper.afterRig(block);
            metronome.afterRig({clickChannel.data(), 1, static_cast<int>(length)});
            start += length;
        }
        allocations += guard.allocationCount();
        clicks = std::move(clickSound);
        return heard;
    }

    std::vector<float> playSilence(int numSamples) {
        return play(std::vector<float>(static_cast<std::size_t>(numSamples)));
    }

    /// Sends a command and lets the looper see it, together with this sound.
    std::vector<float> press(standalone::Looper::Command command, std::span<const float> guitar) {
        looper.send(command);
        return play(guitar);
    }

    standalone::Metronome metronome;
    standalone::Looper looper{metronome};
    int blockSize;
    int allocations = 0;
    /// The clicks during the last call to play().
    std::vector<float> clicks;
};

/// A sine that continues from call to call.
class SineSource {
public:
    SineSource(double frequency, float amplitude, double sampleRate = 48000.0)
        : step(2.0 * std::numbers::pi * frequency / sampleRate)
        , level(amplitude) {}

    std::vector<float> take(int numSamples) {
        std::vector<float> sound(static_cast<std::size_t>(numSamples));
        for (float& sample : sound) {
            sample = level * static_cast<float>(std::sin(step * position));
            position += 1.0;
        }
        return sound;
    }

private:
    double step;
    double position = 0.0;
    float level;
};

/// The largest change from one sample to the next. A click makes it large.
inline float largestStep(std::span<const float> sound) {
    float largest = 0.0F;
    for (std::size_t i = 1; i < sound.size(); ++i) {
        largest = std::max(largest, std::abs(sound[i] - sound[i - 1]));
    }
    return largest;
}

} // namespace valtor::tests
