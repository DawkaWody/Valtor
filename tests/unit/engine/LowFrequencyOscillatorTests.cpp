#include "engine/dsp/LowFrequencyOscillator.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <numbers>

using namespace valtor::engine;
using Catch::Matchers::WithinAbs;

TEST_CASE("LowFrequencyOscillator keeps its rate at every sample rate", "[engine][dsp]") {
    const int sampleRate = GENERATE(44100, 48000, 96000);
    CAPTURE(sampleRate);
    LowFrequencyOscillator oscillator;
    oscillator.prepare(sampleRate);
    oscillator.setRate(2.6F);

    double phase = 0.0;
    for (int i = 0; i < 10 * sampleRate; ++i) {
        phase = oscillator.next();
    }

    CHECK_THAT(std::remainder(phase, 1.0), WithinAbs(0.0, 1e-4)); // 26 whole cycles.
}

TEST_CASE("LowFrequencyOscillator continues smoothly at a new rate", "[engine][dsp]") {
    LowFrequencyOscillator oscillator;
    oscillator.prepare(1000.0);
    oscillator.setRate(1.0F);
    double before = 0.0;
    for (int i = 0; i < 300; ++i) {
        before = oscillator.next();
    }

    oscillator.setRate(5.0F);

    CHECK_THAT(oscillator.next() - before, WithinAbs(0.005, 1e-9));
}

TEST_CASE("The triangle wave starts at zero and rises", "[engine][dsp]") {
    CHECK_THAT(triangleWave(0.0), WithinAbs(0.0, 1e-12));
    CHECK_THAT(triangleWave(0.125), WithinAbs(0.5, 1e-12));
    CHECK_THAT(triangleWave(0.25), WithinAbs(1.0, 1e-12));
    CHECK_THAT(triangleWave(0.5), WithinAbs(0.0, 1e-12));
    CHECK_THAT(triangleWave(0.75), WithinAbs(-1.0, 1e-12));
    CHECK_THAT(triangleWave(1.75), WithinAbs(-1.0, 1e-12));
}

TEST_CASE("A fully rounded triangle is close to a sine wave", "[engine][dsp]") {
    for (int i = 0; i < 100; ++i) {
        const double phase = i / 100.0;
        CAPTURE(phase);
        const double sine = std::sin(2.0 * std::numbers::pi * phase);
        CHECK_THAT(roundedTriangle(triangleWave(phase), 1.0), WithinAbs(sine, 0.03));
        CHECK(roundedTriangle(triangleWave(phase), 0.0) == triangleWave(phase));
    }
}
