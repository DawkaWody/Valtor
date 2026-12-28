#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "tests/support/TestAudio.h"
#include "tests/support/UnitPlayback.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <span>
#include <vector>

namespace valtor::tests {

/// Noise with the same strength at all frequencies, the same on every channel.
[[nodiscard]] inline TestAudio whiteNoise(int numChannels, int numSamples, float amplitude) {
    TestAudio audio{numChannels, numSamples};
    // NOLINTNEXTLINE(bugprone-random-generator-seed): Tests must be repeatable.
    std::minstd_rand random{1};
    for (float& sample : audio.channel(0)) {
        const float share = static_cast<float>(random()) / static_cast<float>(random.max());
        sample = amplitude * (2.0F * share - 1.0F);
    }
    for (int channel = 1; channel < numChannels; ++channel) {
        audio.channel(channel) = audio.channel(0);
    }
    return audio;
}

/// Noise with most of its power below 1 kHz, like a guitar.
[[nodiscard]] inline TestAudio guitarNoise(int numChannels, int numSamples, float amplitude) {
    auto audio = whiteNoise(numChannels, numSamples, amplitude);
    for (int channel = 0; channel < numChannels; ++channel) {
        engine::Biquad trebleCut;
        trebleCut.setCoefficients(engine::BiquadCoefficients::lowPass(48000.0, 1000.0, 0.7));
        for (float& sample : audio.channel(channel)) {
            sample = static_cast<float>(trebleCut.process(sample));
        }
    }
    return audio;
}

/// Where a sound crosses zero upwards, in samples, estimated between samples.
[[nodiscard]] inline std::vector<double> risingCrossings(std::span<const float> samples) {
    std::vector<double> crossings;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        const double before = samples[i - 1];
        const double after = samples[i];
        if (before < 0.0 && after >= 0.0) {
            crossings.push_back(static_cast<double>(i - 1) + before / (before - after));
        }
    }
    return crossings;
}

/// Counts how often a curve rises through a height. Small ripples below the margin
/// don't count.
[[nodiscard]] inline int risesThrough(std::span<const double> curve, double height, double margin) {
    int rises = 0;
    bool isLow = false;
    for (const double value : curve) {
        if (value < height - margin) {
            isLow = true;
        } else if (isLow && value > height + margin) {
            isLow = false;
            ++rises;
        }
    }
    return rises;
}

/// The same sound in new memory. A plain copy would still point to the original.
[[nodiscard]] inline TestAudio copyOf(TestAudio& original) {
    const auto block = original.block();
    TestAudio copy{block.numChannels(), block.numSamples()};
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        copy.channel(channel) = original.channel(channel);
    }
    return copy;
}

/// The largest difference between one long run and the same sound in single samples
/// and odd blocks. Zero if the block size makes no difference.
template <typename UnitType>
[[nodiscard]] float differenceBetweenBlockSizes(TestAudio& input) {
    TestAudio divided = copyOf(input);
    const auto wholeBlock = input.block();
    const engine::ProcessSpec spec{
        .sampleRate = 48000.0,
        .maximumBlockSize = wholeBlock.numSamples(),
        .numChannels = wholeBlock.numChannels(),
    };
    UnitType first;
    first.prepare(spec);
    UnitType second;
    second.prepare(spec);

    first.process(wholeBlock);
    int length = 1;
    for (int start = 0; start < wholeBlock.numSamples(); start += length) {
        length = std::min(start % 3 == 0 ? 1 : 37, wholeBlock.numSamples() - start);
        std::vector<float*> pointers;
        pointers.reserve(static_cast<std::size_t>(wholeBlock.numChannels()));
        for (int channel = 0; channel < wholeBlock.numChannels(); ++channel) {
            pointers.push_back(divided.channel(channel).data() + start);
        }
        second.process({pointers.data(), wholeBlock.numChannels(), length});
    }

    float difference = 0.0F;
    for (std::size_t i = 0; i < input.channel(0).size(); ++i) {
        difference = std::max(difference, std::abs(input.channel(0)[i] - divided.channel(0)[i]));
    }
    return difference;
}

/// The click level of a low note while a knob jumps all over its range.
[[nodiscard]] inline float clicksOfKnob(engine::Unit& unit, int knob) {
    constexpr double sampleRate = 48000.0;
    constexpr int blocksPerJump = 40;
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 1}
    );
    TestAudio audio{1, 3 * static_cast<int>(sampleRate)};
    audio.fillWithSine(110.0F, 0.5F, sampleRate);
    playInBlocks(unit, audio, [&unit, knob](int start) {
        const auto& range = unit.description().parameters[static_cast<std::size_t>(knob)];
        const int jump = start / (playbackBlockSize * blocksPerJump);
        const float position = static_cast<float>((jump * 7) % 11) / 10.0F;
        unit.setParameter(knob, std::lerp(range.minimum, range.maximum, position));
    });
    return peakAbove(section(audio.channel(0), 0.5, 3.0, sampleRate), 5000.0, sampleRate);
}

} // namespace valtor::tests
