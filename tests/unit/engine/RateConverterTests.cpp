#include "engine/dsp/RateConverter.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/ToneAnalysis.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <numbers>
#include <tuple>
#include <vector>

using Catch::Matchers::WithinAbs;
using valtor::engine::RateConverter;
using namespace valtor::tests;

namespace {

double sineAt(double frequency, double seconds) {
    return std::sin(2.0 * std::numbers::pi * frequency * seconds);
}

/// One second of a sine at the new rate, after the filter has settled.
std::vector<float> convertedSine(double frequency, int inputRate, int outputRate) {
    RateConverter converter;
    converter.prepare(inputRate, outputRate, 1);
    std::vector<float> output;
    for (int i = 0; output.size() < 2 * static_cast<std::size_t>(outputRate); ++i) {
        converter.push(static_cast<float>(sineAt(frequency, static_cast<double>(i) / inputRate)));
        while (converter.hasOutput()) {
            output.push_back(converter.next());
        }
    }
    output.erase(output.begin(), output.begin() + outputRate);
    output.resize(static_cast<std::size_t>(outputRate));
    return output;
}

} // namespace

TEST_CASE("RateConverter keeps the audible range and its timing", "[engine][dsp]") {
    const auto [inputRate, outputRate] = GENERATE(
        std::pair{44100, 48000},
        std::pair{48000, 44100},
        std::pair{96000, 48000},
        std::pair{48000, 192000},
        std::pair{48000, 47999}
    );
    const double frequency = GENERATE(82.0, 1000.0, 10000.0, 20000.0);
    CAPTURE(inputRate, outputRate, frequency);

    const auto output = convertedSine(frequency, inputRate, outputRate);

    // Every sample is compared with the sine at that moment, which also finds
    // delays far below one sample.
    double largestError = 0.0;
    for (std::size_t i = 0; i < output.size(); ++i) {
        const double seconds = 1.0 + static_cast<double>(i) / outputRate;
        largestError = std::max(largestError, std::abs(output[i] - sineAt(frequency, seconds)));
    }
    CHECK(largestError < 3.0e-4);
}

TEST_CASE("RateConverter removes what the lower rate can't hold", "[engine][dsp]") {
    // At 44.1 kHz, 25 kHz would be heard at 19.1 kHz. At 48 kHz, 30 kHz at 18 kHz.
    const auto [outputRate, frequency] =
        GENERATE(std::pair{44100, 25000.0}, std::pair{48000, 30000.0});
    CAPTURE(outputRate, frequency);

    const auto output = convertedSine(frequency, 96000, outputRate);

    CHECK(decibels(amplitudeAt(output, outputRate - frequency, outputRate)) < -80.0);
}

TEST_CASE("RateConverter delays by exactly the samples asked for", "[engine][dsp]") {
    constexpr int inputRate = 48000;
    constexpr int outputRate = 44100;
    constexpr int delay = 100;
    constexpr double frequency = 5000.0;
    RateConverter converter;
    converter.prepare(inputRate, outputRate, 4800);
    converter.reset(delay);
    for (int i = 0; i < 4800; ++i) {
        converter.push(static_cast<float>(sineAt(frequency, static_cast<double>(i) / inputRate)));
    }

    double largestError = 0.0;
    for (int i = 0; converter.hasOutput(); ++i) {
        const double output = converter.next();
        if (i > 2 * delay) {
            const double expected = sineAt(frequency, static_cast<double>(i - delay) / outputRate);
            largestError = std::max(largestError, std::abs(output - expected));
        }
    }

    CHECK(largestError < 3.0e-4);
}

TEST_CASE("RateConverter doesn't allocate while playing", "[engine][dsp]") {
    RateConverter converter;
    converter.prepare(44100, 48000, 1);

    const AllocationGuard guard;
    for (int i = 0; i < 1000; ++i) {
        converter.push(0.5F);
        while (converter.hasOutput()) {
            static_cast<void>(converter.next());
        }
    }
    converter.reset(10);
    const int allocations = guard.allocationCount();

    CHECK(allocations == 0);
}
