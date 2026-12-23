#include "engine/amp/TriodeStage.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

using Catch::Matchers::WithinAbs;
using valtor::engine::TriodeCurve;
using valtor::engine::TriodeInput;
using valtor::engine::TriodeStage;

namespace {

constexpr double sampleRate = 192000.0;
constexpr TriodeInput inputParts{
    .sourceOhms = 100e3,
    .couplingFarads = 22e-9,
    .gridLeakOhms = 1e6,
    .cathodeFarads = 25e-6,
};

const TriodeCurve& typicalCurve() {
    static const TriodeCurve curve{
        {.supplyVolts = 270.0, .plateOhms = 100e3, .cathodeOhms = 1500.0}
    };
    return curve;
}

struct Range {
    double lowest = 0.0;
    double highest = 0.0;
};

/// Plays a 1 kHz sine and returns the output range in its last part.
Range playSine(TriodeStage& stage, double volts, double seconds) {
    const int numSamples = static_cast<int>(seconds * sampleRate);
    Range range;
    for (int i = 0; i < numSamples; ++i) {
        const double phase = 2.0 * std::numbers::pi * 1000.0 * i / sampleRate;
        const double output = stage.process(volts * std::sin(phase));
        if (i > numSamples - 1000) {
            range.lowest = std::min(range.lowest, output);
            range.highest = std::max(range.highest, output);
        }
    }
    return range;
}

} // namespace

TEST_CASE("TriodeCurve idles like a real 12AX7 stage", "[engine][amp]") {
    const auto& curve = typicalCurve();

    // Data sheets give about 1.2 to 1.5 V and 0.8 to 1 mA for these parts.
    CHECK_THAT(curve.idleCathodeVolts(), WithinAbs(1.35, 0.2));
    CHECK_THAT(curve.idlePlateCurrent() * 1000.0, WithinAbs(0.9, 0.15));
}

TEST_CASE("TriodeStage amplifies about 60 times and inverts", "[engine][amp]") {
    TriodeStage stage{typicalCurve(), inputParts};
    stage.prepare(sampleRate);

    const auto range = playSine(stage, 0.01, 0.1);
    const double firstOutput = [&] {
        stage.reset();
        return stage.process(0.01);
    }();

    CHECK_THAT(range.highest / 0.01, WithinAbs(60.0, 5.0));
    CHECK(firstOutput < 0.0);
}

TEST_CASE("TriodeStage bends the two halves of a wave differently", "[engine][amp]") {
    TriodeStage stage{typicalCurve(), inputParts};
    stage.prepare(sampleRate);

    const auto range = playSine(stage, 1.0, 0.5);

    CHECK(std::abs(range.highest + range.lowest) > 0.05 * range.highest);
}

TEST_CASE("TriodeStage shifts its bias after an overload and recovers", "[engine][amp]") {
    TriodeStage stage{typicalCurve(), inputParts};
    stage.prepare(sampleRate);

    playSine(stage, 20.0, 0.3);
    const double rightAfter = stage.process(0.0);
    for (int i = 0; i < static_cast<int>(sampleRate); ++i) {
        static_cast<void>(stage.process(0.0));
    }
    const double oneSecondLater = stage.process(0.0);

    CHECK(rightAfter > 20.0); // The tube conducts less, so its plate rests higher.
    CHECK_THAT(oneSecondLater, WithinAbs(0.0, 0.01));
}
