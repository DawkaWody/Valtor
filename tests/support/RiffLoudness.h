#pragma once

#include "engine/dsp/Biquad.h"
#include "model/rig/RigController.h"
#include "tests/support/TestAudio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <utility>
#include <vector>

/// How loud rigs are when a guitar is played through them.
namespace valtor::tests {

inline constexpr double riffSampleRate = 48000.0;
inline constexpr int riffBlockSize = 64;

/// Plucked open strings, made with the Karplus-Strong method.
inline std::vector<float> guitarRiff() {
    constexpr std::array frequencies{82.4, 110.0, 146.8, 196.0, 246.9, 329.6};
    constexpr double secondsBetweenNotes = 0.25;
    constexpr double noteSeconds = 1.2;
    constexpr int numNotes = 8;
    std::vector<float> riff(static_cast<std::size_t>(2.0 * riffSampleRate));
    std::mt19937 random{1}; // NOLINT(cert-msc51-cpp): the same riff every time.
    std::uniform_real_distribution<float> noise{-1.0F, 1.0F};

    for (std::size_t note = 0; note < numNotes; ++note) {
        const double frequency = frequencies[note * 5 % frequencies.size()];
        std::vector<float> string(static_cast<std::size_t>(riffSampleRate / frequency));
        float smoothed = 0.0F;
        for (float& sample : string) {
            smoothed += 0.5F * (noise(random) - smoothed);
            sample = smoothed;
        }
        const auto start = static_cast<std::size_t>(
            static_cast<double>(note) * secondsBetweenNotes * riffSampleRate
        );
        const auto end =
            std::min(riff.size(), start + static_cast<std::size_t>(noteSeconds * riffSampleRate));
        float previous = 0.0F;
        for (std::size_t i = start; i < end; ++i) {
            float& sample = string[(i - start) % string.size()];
            riff[i] += sample;
            sample = 0.498F * (std::exchange(previous, sample) + sample);
        }
    }
    const float peak = std::abs(*std::ranges::max_element(riff, {}, [](float sample) {
        return std::abs(sample);
    }));
    for (float& sample : riff) {
        sample *= 0.25F / peak;
    }
    return riff;
}

/// Level in dB with less bass and more treble, roughly as ears weigh them.
inline double loudnessDb(const model::RigUnits& units, const std::vector<float>& riff) {
    engine::RigPlayer player;
    model::RigController rig{player};
    rig.restore(units);
    rig.prepare(
        {.sampleRate = riffSampleRate, .maximumBlockSize = riffBlockSize, .numChannels = 2}
    );
    engine::Biquad lowCut;
    engine::Biquad trebleBoost;
    lowCut.setCoefficients(engine::BiquadCoefficients::highPass(riffSampleRate, 60.0, 0.5));
    trebleBoost.setCoefficients(
        engine::BiquadCoefficients::highShelf(riffSampleRate, 1700.0, 0.7, 4.0)
    );

    double sum = 0.0;
    TestAudio audio{2, riffBlockSize};
    for (std::size_t start = 0; start + riffBlockSize <= riff.size(); start += riffBlockSize) {
        std::copy_n(&riff[start], riffBlockSize, audio.channel(0).begin());
        player.process(audio.block());
        for (const float sample : audio.channel(0)) {
            const double weighted = trebleBoost.process(lowCut.process(sample));
            sum += weighted * weighted;
        }
    }
    return 10.0 * std::log10(sum / static_cast<double>(riff.size()));
}

} // namespace valtor::tests
