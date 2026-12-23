#include "engine/amp/PowerAmp.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

using Catch::Matchers::WithinAbs;
using valtor::engine::PowerAmp;
using valtor::engine::PushPullCurve;

namespace {

constexpr double sampleRate = 192000.0;

const PushPullCurve& sharedCurve() {
    static const PushPullCurve curve;
    return curve;
}

PowerAmp preparedAmp(double presence) {
    PowerAmp amp{sharedCurve()};
    amp.prepare(sampleRate);
    amp.setPresence(presence);
    return amp;
}

/// Plays a sine and returns the output peak in its last 20 ms.
double playSine(PowerAmp& amp, double frequency, double volts, double seconds) {
    const int numSamples = static_cast<int>(seconds * sampleRate);
    double peak = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        const double phase = 2.0 * std::numbers::pi * frequency * i / sampleRate;
        const double output = amp.process(volts * std::sin(phase));
        if (i > numSamples - static_cast<int>(0.02 * sampleRate)) {
            peak = std::max(peak, std::abs(output));
        }
    }
    return peak;
}

} // namespace

TEST_CASE("PushPullCurve is symmetrical and flattens at high power", "[engine][amp]") {
    const auto& curve = sharedCurve();

    CHECK(curve.output(0.0) == 0.0);
    CHECK(curve.output(-15.0) == -curve.output(15.0));
    const double quietGain = curve.output(1.0);
    const double loudGain = curve.output(61.0) - curve.output(60.0);
    CHECK(loudGain < 0.1 * quietGain);
    CHECK_THAT(curve.output(1000.0), WithinAbs(1.0, 1e-9));
}

TEST_CASE("PowerAmp sags under load and recovers", "[engine][amp]") {
    auto amp = preparedAmp(0.0);

    const double freshPeak = playSine(amp, 500.0, 60.0, 0.021);
    const double saggedPeak = playSine(amp, 500.0, 60.0, 0.5);
    playSine(amp, 500.0, 0.0, 1.0);
    const double recoveredPeak = playSine(amp, 500.0, 60.0, 0.021);

    CHECK(saggedPeak < 0.95 * freshPeak);
    CHECK_THAT(recoveredPeak, WithinAbs(freshPeak, 0.01));
}

TEST_CASE("PowerAmp presence lifts highs only", "[engine][amp]") {
    auto flat = preparedAmp(0.0);
    auto bright = preparedAmp(1.0);

    const double lowChange = playSine(bright, 200.0, 1.0, 0.5) / playSine(flat, 200.0, 1.0, 0.5);
    const double highChange = playSine(bright, 8000.0, 1.0, 0.5) / playSine(flat, 8000.0, 1.0, 0.5);

    CHECK_THAT(lowChange, WithinAbs(1.0, 0.03));
    CHECK(highChange > 2.0);
}
