#include "engine/dsp/Biquad.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <numbers>

using Catch::Matchers::WithinAbs;
using valtor::engine::Biquad;
using valtor::engine::BiquadCoefficients;

namespace {

constexpr double sampleRate = 48000.0;

double gainDbAt(const BiquadCoefficients& coefficients, double frequency) {
    return 20.0 * std::log10(coefficients.magnitudeAt(sampleRate, frequency));
}

} // namespace

TEST_CASE("Biquad filters have the requested shape", "[engine][dsp]") {
    constexpr double butterworth = std::numbers::sqrt2 / 2.0;
    const auto lowPass = BiquadCoefficients::lowPass(sampleRate, 1000.0, butterworth);
    const auto highPass = BiquadCoefficients::highPass(sampleRate, 1000.0, butterworth);
    const auto peak = BiquadCoefficients::peak(sampleRate, 1000.0, 1.0, 6.0);
    const auto lowShelf = BiquadCoefficients::lowShelf(sampleRate, 1000.0, butterworth, -9.0);
    const auto highShelf = BiquadCoefficients::highShelf(sampleRate, 1000.0, butterworth, 9.0);

    CHECK_THAT(gainDbAt(lowPass, 10.0), WithinAbs(0.0, 0.01));
    CHECK_THAT(gainDbAt(lowPass, 1000.0), WithinAbs(-3.01, 0.01));
    CHECK_THAT(gainDbAt(highPass, 1000.0), WithinAbs(-3.01, 0.01));
    CHECK(gainDbAt(highPass, 100.0) < -39.0);
    CHECK_THAT(gainDbAt(peak, 1000.0), WithinAbs(6.0, 0.01));
    CHECK_THAT(gainDbAt(lowShelf, 10.0), WithinAbs(-9.0, 0.05));
    CHECK_THAT(gainDbAt(lowShelf, 20000.0), WithinAbs(0.0, 0.05));
    CHECK_THAT(gainDbAt(highShelf, 10.0), WithinAbs(0.0, 0.05));
    CHECK_THAT(gainDbAt(highShelf, 20000.0), WithinAbs(9.0, 0.05));
}

TEST_CASE("Biquad processes sound as its coefficients predict", "[engine][dsp]") {
    constexpr double frequency = 2000.0;
    const auto coefficients = BiquadCoefficients::lowPass(sampleRate, 1000.0, 0.7);
    Biquad filter;
    filter.setCoefficients(coefficients);

    double peak = 0.0;
    for (int i = 0; i < 9600; ++i) {
        const double input = std::sin(2.0 * std::numbers::pi * frequency * i / sampleRate);
        const double output = filter.process(input);
        if (i > 4800) {
            peak = std::max(peak, std::abs(output));
        }
    }

    CHECK_THAT(peak, WithinAbs(coefficients.magnitudeAt(sampleRate, frequency), 0.005));
}

TEST_CASE("Biquad stays stable when the frequency is above the limit", "[engine][dsp]") {
    Biquad filter;
    filter.setCoefficients(BiquadCoefficients::lowPass(44100.0, 30000.0, 0.7));

    double output = 0.0;
    for (int i = 0; i < 10000; ++i) {
        output = filter.process(1.0);
    }

    CHECK_THAT(output, WithinAbs(1.0, 1e-6));
}

TEST_CASE("Biquad coefficients change without a click", "[engine][dsp]") {
    Biquad filter;
    filter.setCoefficients(BiquadCoefficients::lowPass(sampleRate, 5000.0, 0.7));
    for (int i = 0; i < 10000; ++i) {
        static_cast<void>(filter.process(1.0));
    }

    // Both filters leave constant sound as it is, so nothing should move.
    filter.setCoefficients(BiquadCoefficients::lowPass(sampleRate, 500.0, 0.7));

    for (int i = 0; i < 100; ++i) {
        CHECK_THAT(filter.process(1.0), WithinAbs(1.0, 1e-6));
    }
}
