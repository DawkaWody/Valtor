#pragma once

#include "engine/dsp/Biquad.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <utility>
#include <vector>

namespace valtor::tests {

/// Two seconds of plucked open strings at 48 kHz, as loud as a guitar. Made with the
/// Karplus-Strong method.
[[nodiscard]] inline const std::vector<float>& pluckedStrings() {
    static const auto strings = [] {
        constexpr double sampleRate = 48000.0;
        constexpr std::array frequencies{82.4, 110.0, 146.8, 196.0, 246.9, 329.6};
        constexpr double secondsBetweenNotes = 0.25;
        constexpr double noteSeconds = 1.2;
        constexpr std::size_t numNotes = 8;
        constexpr float guitarPeak = 0.25F;
        std::vector<float> riff(static_cast<std::size_t>(2.0 * sampleRate));
        std::mt19937 random{1}; // NOLINT(cert-msc51-cpp): the same riff every time.
        std::uniform_real_distribution<float> noise{-1.0F, 1.0F};

        for (std::size_t note = 0; note < numNotes; ++note) {
            const double frequency = frequencies.at(note * 5 % frequencies.size());
            std::vector<float> string(static_cast<std::size_t>(sampleRate / frequency));
            float smoothed = 0.0F;
            for (float& sample : string) {
                smoothed += 0.5F * (noise(random) - smoothed);
                sample = smoothed;
            }
            const auto start = static_cast<std::size_t>(
                static_cast<double>(note) * secondsBetweenNotes * sampleRate
            );
            const auto end =
                std::min(riff.size(), start + static_cast<std::size_t>(noteSeconds * sampleRate));
            float previous = 0.0F;
            for (std::size_t i = start; i < end; ++i) {
                float& sample = string[(i - start) % string.size()];
                riff[i] += sample;
                sample = 0.498F * (std::exchange(previous, sample) + sample);
            }
        }
        float peak = 0.0F;
        for (const float sample : riff) {
            peak = std::max(peak, std::abs(sample));
        }
        for (float& sample : riff) {
            sample *= guitarPeak / peak;
        }
        return riff;
    }();
    return strings;
}

/// Level in dB at 48 kHz with less bass and more treble, roughly as ears weigh them.
[[nodiscard]] inline double loudnessDb(const std::vector<float>& samples) {
    constexpr double sampleRate = 48000.0;
    engine::Biquad lowCut;
    engine::Biquad trebleBoost;
    lowCut.setCoefficients(engine::BiquadCoefficients::highPass(sampleRate, 60.0, 0.5));
    trebleBoost.setCoefficients(
        engine::BiquadCoefficients::highShelf(sampleRate, 1700.0, 0.7, 4.0)
    );
    double sum = 1e-30;
    for (const float sample : samples) {
        const double weighted = trebleBoost.process(lowCut.process(sample));
        sum += weighted * weighted;
    }
    return 10.0 * std::log10(sum / static_cast<double>(samples.size()));
}

} // namespace valtor::tests
