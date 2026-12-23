#include "engine/dsp/Decibels.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using namespace valtor::engine;

TEST_CASE("Decibels convert to gain", "[engine][dsp]") {
    CHECK_THAT(decibelsToGain(0.0F), WithinAbs(1.0, 1e-6));
    CHECK_THAT(decibelsToGain(20.0F), WithinAbs(10.0, 1e-4));
    CHECK_THAT(decibelsToGain(-6.0F), WithinAbs(0.5012, 1e-4));
    CHECK(decibelsToGain(silenceDb) == 0.0F);
}

TEST_CASE("Gain converts to decibels and never goes below silence", "[engine][dsp]") {
    CHECK_THAT(gainToDecibels(1.0F), WithinAbs(0.0, 1e-6));
    CHECK_THAT(gainToDecibels(0.1F), WithinAbs(-20.0, 1e-4));
    CHECK(gainToDecibels(0.0F) == silenceDb);
    CHECK(gainToDecibels(1e-30F) == silenceDb);
}
