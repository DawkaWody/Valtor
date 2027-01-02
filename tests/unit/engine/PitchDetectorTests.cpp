#include "engine/analysis/PitchDetector.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <random>
#include <tuple>
#include <vector>

using Catch::Matchers::WithinAbs;
using valtor::engine::detectPitch;

namespace {

constexpr std::size_t blockLength = 8192;
constexpr double twoPi = 2.0 * std::numbers::pi;

/// A steady tone made of the fundamental and its harmonics.
std::vector<float>
tone(double frequency, const std::vector<double>& levels, double sampleRate, double volume = 0.1) {
    std::vector<float> result(blockLength);
    for (std::size_t i = 0; i < result.size(); ++i) {
        double sum = 0.0;
        for (std::size_t harmonic = 1; harmonic <= levels.size(); ++harmonic) {
            const double harmonicFrequency = frequency * static_cast<double>(harmonic);
            if (harmonicFrequency < sampleRate / 2.0) {
                // Different starting points, so that the waveform isn't symmetrical.
                const double start = 0.7 * static_cast<double>(harmonic * harmonic);
                const double time = static_cast<double>(i) / sampleRate;
                sum += levels[harmonic - 1] * std::sin(twoPi * harmonicFrequency * time + start);
            }
        }
        result[i] = static_cast<float>(volume * sum);
    }
    return result;
}

double centsBetween(double frequency, double expected) {
    return 1200.0 * std::log2(frequency / expected);
}

} // namespace

TEST_CASE("The tuner measures steady tones within a cent", "[engine][analysis][slow]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    const auto levels = GENERATE(
        std::vector<double>{1.0},
        std::vector<double>{1.0, 0.5, 0.33, 0.25, 0.2, 0.17},
        std::vector<double>{0.05, 0.6, 1.0, 0.3, 0.5, 0.3, 0.2, 0.3}, // Weak fundamental
        std::vector<double>{0.1, 1.0, 0.15, 0.3, 0.1},                // Strong octave
        std::vector<double>{0.3, 0.5, 0.8, 1.0, 1.0, 0.9, 0.8, 0.6}   // Bright
    );
    double largestError = 0.0;
    int missed = 0;

    // From low B on a bass to high E at the 24th fret, in uneven steps.
    for (int step = 0; step <= 40; ++step) {
        const double frequency = 30.0 * std::exp2(step * std::log2(1319.0 / 30.0) / 40.0);
        const auto pitch = detectPitch(tone(frequency, levels, sampleRate), sampleRate);
        if (pitch) {
            largestError =
                std::max(largestError, std::abs(centsBetween(pitch->frequency, frequency)));
        } else {
            ++missed;
        }
    }

    CAPTURE(sampleRate, levels);
    CHECK(missed == 0);
    CHECK(largestError < 1.0);
}

TEST_CASE("The tuner follows a slightly noisy tone", "[engine][analysis]") {
    const double frequency = GENERATE(30.87, 82.41, 329.63);
    CAPTURE(frequency);
    auto samples = tone(frequency, {1.0, 0.5, 0.3}, 48000.0);
    std::mt19937 random{5};
    std::normal_distribution<float> noise{0.0F, 0.003F};
    for (float& sample : samples) {
        sample += noise(random);
    }

    const auto pitch = detectPitch(samples, 48000.0);

    REQUIRE(pitch);
    CHECK_THAT(centsBetween(pitch->frequency, frequency), WithinAbs(0.0, 1.0));
    CHECK(pitch->clarity > 0.95F);
    CHECK(pitch->clarity <= 1.0F);
}

TEST_CASE("The tuner ignores a constant offset", "[engine][analysis]") {
    auto samples = tone(110.0, {1.0}, 48000.0);
    for (float& sample : samples) {
        sample += 0.5F;
    }

    const auto pitch = detectPitch(samples, 48000.0);

    REQUIRE(pitch);
    CHECK_THAT(centsBetween(pitch->frequency, 110.0), WithinAbs(0.0, 1.0));
}

TEST_CASE("The tuner shows nothing for silence", "[engine][analysis]") {
    const std::vector<float> silence(blockLength, 0.0F);
    const std::vector<float> offset(blockLength, 0.5F);

    CHECK_FALSE(detectPitch(silence, 48000.0));
    CHECK_FALSE(detectPitch(offset, 48000.0));
    CHECK_FALSE(detectPitch(tone(50.0, {1.0}, 48000.0, 0.0003), 48000.0)); // Mains hum
}

TEST_CASE("The tuner shows nothing for noise", "[engine][analysis]") {
    // How much of the previous sample stays: from white noise to deep rumble.
    const float smoothing = GENERATE(0.0F, 0.95F, 0.998F);
    CAPTURE(smoothing);
    std::mt19937 random{7};
    std::normal_distribution<float> noise{0.0F, 0.05F};
    int detections = 0;

    for (int attempt = 0; attempt < 50; ++attempt) {
        std::vector<float> samples(blockLength);
        float previous = 0.0F;
        for (float& sample : samples) {
            previous = smoothing * previous + noise(random);
            sample = previous;
        }
        detections += detectPitch(samples, 48000.0) ? 1 : 0;
    }

    CHECK(detections == 0);
}

TEST_CASE("The tuner survives unusable input", "[engine][analysis]") {
    auto invalid = tone(110.0, {1.0}, 48000.0);
    invalid[blockLength / 2] = std::numeric_limits<float>::quiet_NaN();
    invalid[blockLength - 100] = std::numeric_limits<float>::infinity();
    const std::vector<float> tooShort(50, 0.5F);

    CHECK_FALSE(detectPitch({}, 48000.0));
    CHECK_FALSE(detectPitch(tooShort, 48000.0));
    CHECK_FALSE(detectPitch(invalid, 48000.0));
}

TEST_CASE("The tuner survives a change from one note to another", "[engine][analysis]") {
    // These pairs once led it far outside the sound, which crashed the app.
    const auto [first, second, change] = GENERATE(
        std::tuple{262.0, 214.0, std::size_t{4000}},
        std::tuple{330.0, 269.0, std::size_t{4000}},
        std::tuple{247.0, 93.0, std::size_t{3000}},
        std::tuple{392.0, 76.0, std::size_t{2000}},
        std::tuple{269.0, 124.0, std::size_t{3000}},
        std::tuple{539.0, 440.0, std::size_t{4000}},
        std::tuple{143.0, 85.0, std::size_t{3000}},
        std::tuple{906.0, 175.0, std::size_t{2000}}
    );
    CAPTURE(first, second, change);
    auto samples = tone(first, {1.0}, 48000.0);
    const auto next = tone(second, {1.0}, 48000.0);
    std::copy(
        next.begin() + static_cast<std::ptrdiff_t>(change),
        next.end(),
        samples.begin() + static_cast<std::ptrdiff_t>(change)
    );

    const auto pitch = detectPitch(samples, 48000.0);

    CHECK((!pitch || std::isfinite(pitch->frequency)));
}
