// The physics behind the parts that amps and pedals can be built from.

#include "engine/amp/OutputTransformer.h"
#include "engine/amp/PowerAmp.h"
#include "engine/amp/ShelvingToneStack.h"
#include "engine/amp/TriodeCurve.h"
#include "engine/dsp/FeedbackDiodeClipper.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using namespace valtor::engine;

namespace {

constexpr double sampleRate = 192000.0;

/// Plays a sine and returns the output peak in its last quarter.
template <typename Process>
double peakOfSine(double frequency, double amplitude, Process process) {
    constexpr int numSamples = static_cast<int>(sampleRate) / 2;
    double peak = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        const double phase = 2.0 * std::numbers::pi * frequency * i / sampleRate;
        const double output = process(amplitude * std::sin(phase));
        if (i > numSamples / 4 * 3) {
            peak = std::max(peak, std::abs(output));
        }
    }
    return peak;
}

double shelvingGain(double frequency, double treble, double mid, double bass) {
    ShelvingToneStack stack;
    stack.prepare(sampleRate);
    stack.setControls(treble, mid, bass);
    return peakOfSine(frequency, 1.0, [&stack](double value) { return stack.process(value); });
}

/// How far the output falls behind a straight line, when it is this many times as loud
/// as a quiet sound.
double transformerShare(TransformerKind kind, double frequency, double amplitude) {
    OutputTransformer transformer{kind};
    transformer.prepare(sampleRate);
    return peakOfSine(
               frequency,
               amplitude,
               [&transformer](double value) { return transformer.process(value); }
           ) /
           amplitude;
}

} // namespace

TEST_CASE("Triodes conduct as their data sheets say", "[engine][amp]") {
    // Typical operation in the data sheets, all with 250 V at the plate.
    struct Operation {
        PreampTube tube;
        double gridVolts;
        double milliamperes;
    };

    const auto [tube, gridVolts, milliamperes] = GENERATE(
        Operation{PreampTube::tube12ax7, -2.0, 1.2},
        Operation{PreampTube::tube12at7, -2.0, 10.0},
        Operation{PreampTube::tube12au7, -8.5, 10.5}
    );
    CAPTURE(static_cast<int>(tube));

    const double current = triodePlateCurrent(modelOf(tube), 250.0, gridVolts);

    CHECK_THAT(current * 1000.0, WithinRel(milliamperes, 0.35));
}

TEST_CASE("Power tubes conduct as their data sheets say", "[engine][amp]") {
    // Typical class A operation in the data sheets, with 250 V at plate and screen.
    struct Operation {
        PowerTube tube;
        double gridVolts;
        double milliamperes;
    };

    const auto [tube, gridVolts, milliamperes] = GENERATE(
        Operation{PowerTube::tube6l6, -14.0, 72.0},
        Operation{PowerTube::el34, -13.5, 100.0},
        Operation{PowerTube::tube6v6, -12.5, 45.0},
        Operation{PowerTube::el84, -7.3, 48.0},
        Operation{PowerTube::kt88, -15.0, 140.0}
    );
    CAPTURE(static_cast<int>(tube));

    const double current = powerTubePlateCurrent(modelOf(tube), 250.0, 250.0, gridVolts);

    CHECK_THAT(current * 1000.0, WithinRel(milliamperes, 0.15));
}

TEST_CASE("Small power tubes reach their limit earlier", "[engine][amp]") {
    // The output at which the gain has dropped to half.
    const auto headroom = [](PowerTube tube) {
        const PushPullCurve curve{tube};
        const double quietGain = curve.output(1.0);
        double volts = 1.0;
        while (curve.output(volts + 1.0) - curve.output(volts) > 0.5 * quietGain) {
            volts += 1.0;
        }
        return curve.output(volts);
    };

    CHECK(headroom(PowerTube::el84) < 0.9 * headroom(PowerTube::tube6v6));
    CHECK(headroom(PowerTube::tube6v6) < 0.85 * headroom(PowerTube::tube6l6));
    CHECK(headroom(PowerTube::kt88) > 1.1 * headroom(PowerTube::tube6l6));
}

TEST_CASE("A cold bias leaves a gap where the power tubes hand over", "[engine][amp]") {
    const PushPullCurve curve;
    const auto gapDepth = [&curve](double bias) { // Below 1, quiet sound gets less gain.
        return (curve.output(1.0, bias) / 1.0) / (curve.output(25.0, bias) / 25.0);
    };

    CHECK(gapDepth(0.0) < 0.8);
    CHECK(gapDepth(0.0) < gapDepth(0.5));
    CHECK(gapDepth(1.0) > gapDepth(0.5));
    CHECK(curve.output(-10.0, 0.1) == -curve.output(10.0, 0.1));
    CHECK_THAT(
        curve.output(10.0, 0.125), // Halfway between two calculated positions.
        WithinAbs(0.5 * (curve.output(10.0, 0.0) + curve.output(10.0, 0.25)), 1e-12)
    );
}

TEST_CASE("The sag control goes from none to far more than usual", "[engine][amp]") {
    const PushPullCurve curve;
    const auto loudPeak = [&curve](double sag) {
        PowerAmp amp{curve};
        amp.prepare(sampleRate);
        amp.setSag(sag);
        return peakOfSine(500.0, 60.0, [&amp](double value) { return amp.process(value); });
    };

    const double firm = loudPeak(0.0);

    const double usualLoss = firm - loudPeak(0.5);
    CHECK(usualLoss > 0.03);
    CHECK(firm - loudPeak(1.0) > 2.0 * usualLoss);
}

TEST_CASE("Small transformers saturate on loud low notes only", "[engine][amp]") {
    const auto kind = GENERATE(TransformerKind::vintage, TransformerKind::small);
    CAPTURE(static_cast<int>(kind));

    const double lowLoss = transformerShare(kind, 82.0, 1.0) / transformerShare(kind, 82.0, 0.01);
    const double highLoss =
        transformerShare(kind, 1000.0, 1.0) / transformerShare(kind, 1000.0, 0.01);

    CHECK(lowLoss < 0.97);
    CHECK_THAT(highLoss, WithinAbs(1.0, 0.001));
    CHECK_THAT(transformerShare(TransformerKind::fullRange, 82.0, 1.0), WithinAbs(1.0, 0.02));
}

TEST_CASE("The shelving tone stack can be flat", "[engine][amp]") {
    const double middle = shelvingGain(1000.0, 0.1, 1.0, 0.1);

    for (const double frequency : {50.0, 200.0, 5000.0}) {
        CAPTURE(frequency);
        const double gain = shelvingGain(frequency, 0.1, 1.0, 0.1);
        CHECK_THAT(20.0 * std::log10(gain / middle), WithinAbs(0.0, 2.0));
    }
}

TEST_CASE("The knobs of the shelving tone stack don't affect each other", "[engine][amp]") {
    const auto changeDb = [](double frequency, auto from, auto to) {
        return 20.0 * std::log10(
                          shelvingGain(frequency, to[0], to[1], to[2]) /
                          shelvingGain(frequency, from[0], from[1], from[2])
                      );
    };
    using Knobs = std::array<double, 3>; // Treble, mid and bass.

    CHECK(changeDb(50.0, Knobs{0.1, 1.0, 0.0}, Knobs{0.1, 1.0, 1.0}) > 20.0);
    CHECK_THAT(changeDb(8000.0, Knobs{0.1, 1.0, 0.0}, Knobs{0.1, 1.0, 1.0}), WithinAbs(0.0, 1.0));
    CHECK(changeDb(8000.0, Knobs{0.0, 1.0, 0.1}, Knobs{1.0, 1.0, 0.1}) > 20.0);
    CHECK_THAT(changeDb(50.0, Knobs{0.0, 1.0, 0.1}, Knobs{1.0, 1.0, 0.1}), WithinAbs(0.0, 1.0));
    CHECK(changeDb(560.0, Knobs{0.1, 0.0, 0.1}, Knobs{0.1, 1.0, 0.1}) > 8.0);
    CHECK_THAT(changeDb(50.0, Knobs{0.1, 0.0, 0.1}, Knobs{0.1, 1.0, 0.1}), WithinAbs(0.0, 1.0));
}

TEST_CASE("The shelving tone stack never amplifies, even when its knobs jump", "[engine][amp]") {
    ShelvingToneStack stack;
    stack.prepare(sampleRate);
    int samples = 0;

    const double peak = peakOfSine(100.0, 1.0, [&](double value) {
        if (samples++ % 64 == 0) {
            const double position = samples % 128 < 64 ? 0.0 : 1.0;
            stack.setControls(position, position, position);
        }
        return stack.process(value);
    });

    CHECK(peak < 1.1);
}

TEST_CASE("Each kind of diode drops its typical voltage", "[engine][dsp]") {
    // Too little to take current away from the diodes.
    constexpr double conductance = 1e-9;

    const double silicon = diodePairVolts(1e-3, conductance, 0.5, diodePair(DiodeKind::silicon));
    const double germanium =
        diodePairVolts(1e-3, conductance, 0.5, diodePair(DiodeKind::germanium));
    const double led = diodePairVolts(20e-3, conductance, 0.5, diodePair(DiodeKind::led));

    CHECK_THAT(silicon, WithinAbs(0.6, 0.05));
    CHECK_THAT(germanium, WithinAbs(0.25, 0.03));
    CHECK_THAT(led, WithinAbs(2.0, 0.05));
}

TEST_CASE("The diode solver fulfils the equation of every kind", "[engine][dsp]") {
    const auto& diodes = diodePair(GENERATE(DiodeKind::led, DiodeKind::germanium));
    const double amperes = GENERATE(-1e-2, -1e-4, 1e-9, 1e-6, 1e-3, 1.0);
    const double conductance = GENERATE(1e-6, 1e-5, 1e-3);
    const double guess = GENERATE(-3.0, 0.0, 0.3, 3.0);
    CAPTURE(diodes.slopeVolts, amperes, conductance, guess);

    const double volts = diodePairVolts(amperes, conductance, guess, diodes);

    const double current =
        conductance * volts + 2.0 * diodes.saturationAmperes * std::sinh(volts / diodes.slopeVolts);
    CHECK_THAT(current, WithinRel(amperes, 1e-4));
}
