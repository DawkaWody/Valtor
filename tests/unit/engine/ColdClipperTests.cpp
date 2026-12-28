#include "engine/amp/ColdClipper.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::ColdClipper;

namespace {

const ColdClipper& typicalClipper() {
    static const ColdClipper clipper{
        {.supplyVolts = 350.0, .plateOhms = 100e3, .cathodeOhms = 39e3}
    };
    return clipper;
}

} // namespace

TEST_CASE("ColdClipper amplifies little and inverts", "[engine][amp]") {
    const auto& clipper = typicalClipper();

    const double gain = (clipper.process(0.1) - clipper.process(-0.1)) / 0.2;

    // The published analysis of such a stage gives 7.7 dB, a factor of 2.4.
    CHECK_THAT(gain, WithinAbs(-2.4, 0.2));
    CHECK(clipper.process(0.0) == 0.0);
}

TEST_CASE("ColdClipper cuts off only one half of a wave", "[engine][amp]") {
    const auto& clipper = typicalClipper();

    const double cutHalf = clipper.process(-60.0);
    const double openHalf = -clipper.process(60.0);

    CHECK(cutHalf < 12.0);
    CHECK_THAT(clipper.process(-10.0), WithinAbs(cutHalf, 0.1));
    CHECK(openHalf > 10.0 * cutHalf);
}
