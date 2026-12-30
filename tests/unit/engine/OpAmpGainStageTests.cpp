#include "engine/dsp/OpAmpGainStage.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using valtor::engine::OpAmpGainParts;
using valtor::engine::OpAmpGainStage;

namespace {

constexpr double sampleRate = 192000.0;
constexpr double feedbackOhms = 10e3;

/// Both paths let everything above a few Hz pass, so the gain is easy to calculate.
constexpr OpAmpGainParts simpleParts{
    .groundPaths = {{{.ohms = 1e3, .farads = 1e-3}, {.ohms = 1e3, .farads = 1e-3}}},
    .gainBandwidthHertz = 1e6,
    .voltsPerSecond = 0.3e6,
    .maximumVolts = 4.0,
};
constexpr double expectedGain = 1.0 + feedbackOhms / 500.0;

struct Result {
    double peak = 0.0;
    double fastestStep = 0.0;
};

Result playSine(double frequency, double amplitude) {
    OpAmpGainStage stage{simpleParts};
    stage.prepare(sampleRate);
    stage.setFeedbackOhms(feedbackOhms);
    Result result;
    double previous = 0.0;
    for (int i = 0; i < 19200; ++i) {
        const double angle = 2.0 * std::numbers::pi * frequency * i / sampleRate;
        const double output = stage.process(amplitude * std::sin(angle));
        result.peak = std::max(result.peak, std::abs(output));
        result.fastestStep = std::max(result.fastestStep, std::abs(output - previous));
        previous = output;
    }
    return result;
}

} // namespace

TEST_CASE("OpAmpGainStage has the gain set by its resistors", "[engine][dsp]") {
    CHECK_THAT(playSine(500.0, 0.01).peak, WithinRel(0.01 * expectedGain, 0.02));
}

TEST_CASE("OpAmpGainStage loses treble when its speed runs out", "[engine][dsp]") {
    // At this frequency its own gain has fallen to the gain that the resistors ask for.
    const double limit = simpleParts.gainBandwidthHertz / expectedGain;

    CHECK(playSine(limit, 0.0001).peak < 0.8 * 0.0001 * expectedGain);
}

TEST_CASE("OpAmpGainStage stays within its supply and speed", "[engine][dsp]") {
    const auto result = playSine(5000.0, 1.0);

    CHECK_THAT(result.peak, WithinAbs(simpleParts.maximumVolts, 0.5));
    CHECK(result.peak <= simpleParts.maximumVolts);
    CHECK(result.fastestStep <= simpleParts.voltsPerSecond / sampleRate + 1e-9);
}
