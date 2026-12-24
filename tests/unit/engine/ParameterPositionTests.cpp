#include "engine/core/ParameterPosition.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinRel;
using namespace valtor::engine;

namespace {

constexpr ParameterDescription frequency{
    .id = "f",
    .name = "F",
    .unitOfMeasure = "Hz",
    .minimum = 20.0F,
    .maximum = 2000.0F,
    .defaultValue = 200.0F,
    .scale = ParameterScale::logarithmic,
};

constexpr ParameterDescription level{
    .id = "l",
    .name = "L",
    .unitOfMeasure = "dB",
    .minimum = -60.0F,
    .maximum = 12.0F,
    .defaultValue = 0.0F,
};

} // namespace

TEST_CASE("Knob positions cover the whole range", "[engine][parameters]") {
    CHECK(valueAtPosition(level, 0.0F) == -60.0F);
    CHECK(valueAtPosition(level, 1.0F) == 12.0F);
    CHECK(valueAtPosition(frequency, 0.0F) == 20.0F);
    CHECK_THAT(valueAtPosition(frequency, 0.5F), WithinRel(200.0F, 0.001F));
    CHECK(valueAtPosition(frequency, 5.0F) <= 2000.0F);
}

TEST_CASE("Knob positions and values convert both ways", "[engine][parameters]") {
    const float position = GENERATE(0.01F, 0.3F, 0.77F, 1.0F);

    CHECK_THAT(
        positionOfValue(level, valueAtPosition(level, position)), WithinRel(position, 0.001F)
    );
    CHECK_THAT(
        positionOfValue(frequency, valueAtPosition(frequency, position)),
        WithinRel(position, 0.001F)
    );
}
