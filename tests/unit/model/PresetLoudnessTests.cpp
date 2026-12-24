#include "engine/dsp/Biquad.h"
#include "model/library/BuiltInPresets.h"
#include "model/rig/RigController.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <utility>
#include <vector>

using valtor::engine::Biquad;
using valtor::engine::BiquadCoefficients;
using valtor::engine::RigPlayer;
using valtor::tests::TestAudio;
using namespace valtor::model;

namespace {

constexpr double sampleRate = 48000.0;
constexpr int blockSize = 64;

/// Plucked open strings, made with the Karplus-Strong method.
std::vector<float> guitarRiff() {
    constexpr std::array frequencies{82.4, 110.0, 146.8, 196.0, 246.9, 329.6};
    constexpr double secondsBetweenNotes = 0.25;
    constexpr double noteSeconds = 1.2;
    constexpr int numNotes = 8;
    std::vector<float> riff(static_cast<std::size_t>(2.0 * sampleRate));
    std::mt19937 random{1}; // NOLINT(cert-msc51-cpp): the same riff every time.
    std::uniform_real_distribution<float> noise{-1.0F, 1.0F};

    for (std::size_t note = 0; note < numNotes; ++note) {
        const double frequency = frequencies[note * 5 % frequencies.size()];
        std::vector<float> string(static_cast<std::size_t>(sampleRate / frequency));
        float smoothed = 0.0F;
        for (float& sample : string) {
            smoothed += 0.5F * (noise(random) - smoothed);
            sample = smoothed;
        }
        const auto start =
            static_cast<std::size_t>(static_cast<double>(note) * secondsBetweenNotes * sampleRate);
        const auto end =
            std::min(riff.size(), start + static_cast<std::size_t>(noteSeconds * sampleRate));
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
double loudnessDb(const std::vector<UnitState>& units, const std::vector<float>& riff) {
    RigPlayer player;
    RigController rig{player};
    rig.restore(units);
    rig.prepare({.sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2});
    Biquad lowCut;
    Biquad trebleBoost;
    lowCut.setCoefficients(BiquadCoefficients::highPass(sampleRate, 60.0, 0.5));
    trebleBoost.setCoefficients(BiquadCoefficients::highShelf(sampleRate, 1700.0, 0.7, 4.0));

    double sum = 0.0;
    TestAudio audio{2, blockSize};
    for (std::size_t start = 0; start + blockSize <= riff.size(); start += blockSize) {
        std::copy_n(&riff[start], blockSize, audio.channel(0).begin());
        player.process(audio.block());
        for (const float sample : audio.channel(0)) {
            const double weighted = trebleBoost.process(lowCut.process(sample));
            sum += weighted * weighted;
        }
    }
    return 10.0 * std::log10(sum / static_cast<double>(riff.size()));
}

} // namespace

TEST_CASE("Built-in presets are about equally loud", "[model][preset]") {
    const auto riff = guitarRiff();
    const auto presets = builtInPresets();
    const double reference = loudnessDb(presets.front().units, riff);

    for (const auto& preset : presets) {
        const double difference = loudnessDb(preset.units, riff) - reference;
        CAPTURE(preset.name, difference);
        CHECK(std::abs(difference) < 1.5);
    }
}
