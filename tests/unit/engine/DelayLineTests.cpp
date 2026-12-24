#include "engine/dsp/DelayLine.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using Catch::Matchers::WithinAbs;
using valtor::engine::DelayLine;

TEST_CASE("DelayLine returns earlier samples up to its maximum", "[engine][dsp]") {
    DelayLine line;
    line.prepare(100);

    for (int i = 1; i <= 1000; ++i) {
        line.push(static_cast<float>(i));
    }

    CHECK(line.read(1) == 1000.0F);
    CHECK(line.read(100) == 901.0F);
}

TEST_CASE("DelayLine is silent after a reset until new sound arrives", "[engine][dsp]") {
    DelayLine line;
    line.prepare(8);
    for (int i = 0; i < 20; ++i) {
        line.push(1.0F);
    }

    line.reset();
    line.push(0.5F);

    CHECK(line.read(1) == 0.5F);
    CHECK(line.read(2) == 0.0F);
    CHECK(line.read(8) == 0.0F);
}

TEST_CASE("DelayLine reads accurately between samples", "[engine][dsp]") {
    constexpr float step = 0.1F;
    DelayLine line;
    line.prepare(64);
    for (int i = 0; i < 64; ++i) {
        line.push(std::sin(step * static_cast<float>(i)));
    }

    const float result = line.readBetween(10, 0.3F);

    // The last sample, at a delay of 1, has position 63.
    CHECK_THAT(result, WithinAbs(std::sin(step * (64.0F - 10.3F)), 1e-4));
}
