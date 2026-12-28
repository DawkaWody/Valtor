#include "engine/dsp/TransistorPairFuzz.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <random>

using valtor::engine::TransistorPairFuzz;

namespace {

constexpr double supplyVolts = 9.0;

TransistorPairFuzz makeFuzz(double sampleRate, double fuzz) {
    TransistorPairFuzz result;
    result.prepare(sampleRate);
    result.setFuzz(fuzz);
    result.reset();
    return result;
}

} // namespace

TEST_CASE("TransistorPairFuzz rests at its working point", "[engine][dsp]") {
    auto fuzz = makeFuzz(192000.0, GENERATE(0.0, 0.5, 1.0));
    double largest = 0.0;

    for (int i = 0; i < 20000; ++i) {
        largest = std::max(largest, std::abs(fuzz.process(0.0)));
    }

    CHECK(largest == 0.0);
}

TEST_CASE("TransistorPairFuzz has room to swing both ways", "[engine][dsp]") {
    auto fuzz = makeFuzz(192000.0, 1.0);
    double lowest = 0.0;
    double highest = 0.0;

    for (int i = 0; i < 19200; ++i) {
        const double output = fuzz.process(0.25 * std::sin(0.0072 * i));
        lowest = std::min(lowest, output);
        highest = std::max(highest, output);
    }

    CHECK(lowest < -3.0);
    CHECK(highest > 3.0);
    CHECK(highest - lowest < supplyVolts);
}

TEST_CASE("TransistorPairFuzz recovers from any input", "[engine][dsp]") {
    const double sampleRate = GENERATE(88200.0, 192000.0, 768000.0);
    CAPTURE(sampleRate);
    auto fuzz = makeFuzz(sampleRate, 1.0);
    std::mt19937 random{1}; // NOLINT(cert-msc51-cpp): the same noise every time.
    std::uniform_real_distribution<double> noise{-10.0, 10.0};
    double largest = 0.0;

    for (int i = 0; i < 20000; ++i) {
        fuzz.setFuzz(i % 200 < 100 ? 0.0 : 1.0);
        // Full jumps between samples, far above anything a guitar can do.
        largest = std::max(largest, std::abs(fuzz.process(noise(random))));
    }
    double rest = 0.0;
    for (int i = 0; i < static_cast<int>(sampleRate) * 3; ++i) {
        rest = fuzz.process(0.0);
    }

    CHECK(largest < supplyVolts);
    CHECK(std::abs(rest) < 1e-3);
}
