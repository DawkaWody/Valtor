#include "engine/dsp/FeedbackDiodeClipper.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using Catch::Matchers::WithinRel;
using valtor::engine::diodePairVolts;

TEST_CASE("Diode solver fulfils the circuit equation from any guess", "[engine][dsp]") {
    // The same 1N4148 values as in the solver.
    constexpr double pairAmperes = 2.0 * 4.352e-9;
    constexpr double slopeVolts = 1.906 * 0.02585;
    const double amperes = GENERATE(-1.0, -1e-3, -1e-6, 1e-9, 1e-7, 1e-5, 1e-4, 1e-2, 1.0);
    const double conductance = GENERATE(1e-6, 1e-5, 1e-3);
    const double guess = GENERATE(-2.0, 0.0, 0.3, 2.0);
    CAPTURE(amperes, conductance, guess);

    const double volts = diodePairVolts(amperes, conductance, guess);

    const double current = conductance * volts + pairAmperes * std::sinh(volts / slopeVolts);
    CHECK_THAT(current, WithinRel(amperes, 1e-4));
}

TEST_CASE("Diode solver returns exact silence without current", "[engine][dsp]") {
    CHECK(diodePairVolts(0.0, 1e-5, 0.0) == 0.0);
}
