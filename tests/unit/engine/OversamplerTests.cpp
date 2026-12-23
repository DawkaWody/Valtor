#include "engine/dsp/Oversampler.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/ToneAnalysis.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::Oversampler;
using namespace valtor::tests;

namespace {

constexpr double sampleRate = 44100.0; // The hardest case: 20 kHz is close to the limit.
constexpr int settlingSamples = 4410;

double sineAt(double frequency, int position, double rate) {
    return std::sin(2.0 * std::numbers::pi * frequency * position / rate);
}

/// One second of a sine after going up and down again with a process in between.
template <typename Process>
std::vector<float> oversampledSine(double frequency, Process&& process) {
    Oversampler oversampler;
    std::vector<float> output;
    for (int i = -settlingSamples; i < static_cast<int>(sampleRate); ++i) {
        auto samples = oversampler.upsample(sineAt(frequency, i, sampleRate));
        for (double& sample : samples) {
            sample = process(sample);
        }
        const double result = oversampler.downsample(samples);
        if (i >= 0) {
            output.push_back(static_cast<float>(result));
        }
    }
    return output;
}

double distort(double sample) {
    return std::tanh(5.0 * sample);
}

} // namespace

TEST_CASE("Oversampler keeps the audible range unchanged", "[engine][dsp]") {
    const double frequency = GENERATE(20.0, 1000.0, 10000.0, 18000.0, 20000.0);
    CAPTURE(frequency);

    const auto output = oversampledSine(frequency, [](double sample) { return sample; });

    CHECK_THAT(decibels(amplitudeAt(output, frequency, sampleRate)), WithinAbs(0.0, 0.01));
}

TEST_CASE("Oversampler creates no mirror images when going up", "[engine][dsp]") {
    constexpr double frequency = 15000.0;
    constexpr double highRate = sampleRate * Oversampler::factor;
    Oversampler oversampler;
    std::vector<float> output;

    for (int i = -settlingSamples; i < static_cast<int>(sampleRate); ++i) {
        const auto samples = oversampler.upsample(sineAt(frequency, i, sampleRate));
        if (i >= 0) {
            for (const double sample : samples) {
                output.push_back(static_cast<float>(sample));
            }
        }
    }

    CHECK_THAT(decibels(amplitudeAt(output, frequency, highRate)), WithinAbs(0.0, 0.01));
    CHECK(decibels(amplitudeAt(output, sampleRate - frequency, highRate)) < -75.0);
    CHECK(decibels(amplitudeAt(output, sampleRate + frequency, highRate)) < -75.0);
    CHECK(decibels(amplitudeAt(output, 2.0 * sampleRate - frequency, highRate)) < -75.0);
}

TEST_CASE("Oversampler removes sound that would alias when going down", "[engine][dsp]") {
    constexpr double highRate = sampleRate * Oversampler::factor;
    // Without a filter, both would turn into a clear 4.1 kHz tone.
    const double frequency = GENERATE(40000.0, 84100.0);
    CAPTURE(frequency);
    Oversampler oversampler;
    double peak = 0.0;

    for (int i = 0; i < 2 * settlingSamples; ++i) {
        Oversampler::Samples samples{};
        for (int j = 0; j < Oversampler::factor; ++j) {
            samples[static_cast<std::size_t>(j)] =
                sineAt(frequency, i * Oversampler::factor + j, highRate);
        }
        const double output = oversampler.downsample(samples);
        if (i > settlingSamples) {
            peak = std::max(peak, std::abs(output));
        }
    }

    CHECK(decibels(peak) < -75.0);
}

TEST_CASE("Oversampler makes a distorted high note alias much less", "[engine][dsp]") {
    constexpr double frequency = 6000.0;
    // The ninth harmonic, 54 kHz, folds back to this frequency.
    constexpr double aliasFrequency = 9.0 * frequency - sampleRate;
    std::vector<float> plain;
    plain.reserve(static_cast<std::size_t>(sampleRate));
    for (int i = 0; i < static_cast<int>(sampleRate); ++i) {
        plain.push_back(static_cast<float>(distort(sineAt(frequency, i, sampleRate))));
    }

    const auto oversampled = oversampledSine(frequency, distort);

    const double plainAlias = decibels(amplitudeAt(plain, aliasFrequency, sampleRate));
    const double oversampledAlias = decibels(amplitudeAt(oversampled, aliasFrequency, sampleRate));
    CHECK(oversampledAlias < plainAlias - 50.0);
}

TEST_CASE("Oversampler delays the sound by less than five samples", "[engine][dsp]") {
    constexpr double frequency = 1000.0;

    const auto output = oversampledSine(frequency, [](double sample) { return sample; });

    double sineShare = 0.0;
    double cosineShare = 0.0;
    for (std::size_t i = 0; i < output.size(); ++i) {
        const auto position = static_cast<int>(i);
        sineShare += static_cast<double>(output[i]) * sineAt(frequency, position, sampleRate);
        cosineShare += static_cast<double>(output[i]) *
                       std::cos(2.0 * std::numbers::pi * frequency * position / sampleRate);
    }
    const double delayCycles = std::atan2(-cosineShare, sineShare) / (2.0 * std::numbers::pi);
    const double delaySamples = delayCycles * sampleRate / frequency;
    CHECK(delaySamples > 0.0);
    CHECK(delaySamples < 5.0);
}

TEST_CASE("Oversampler does not allocate while processing", "[engine][dsp]") {
    Oversampler oversampler;
    double output = 0.0;

    const AllocationGuard guard;
    for (int i = 0; i < 100; ++i) {
        output += oversampler.downsample(oversampler.upsample(0.5));
    }
    const int allocations = guard.allocationCount();

    CHECK(allocations == 0);
    CHECK(output > 0.0);
}
