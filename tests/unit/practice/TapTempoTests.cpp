#include "standalone/practice/TapTempo.h"

#include <catch2/catch_test_macros.hpp>

using valtor::standalone::TapTempo;

TEST_CASE("TapTempo finds the tempo of uneven taps", "[practice][tempo]") {
    TapTempo taps;

    CHECK_FALSE(taps.tap(1000.0));
    CHECK(taps.tap(1510.0) == 118.0);
    CHECK(taps.tap(1995.0) == 121.0);
    CHECK(taps.tap(2500.0) == 120.0);
}

TEST_CASE("TapTempo starts again after a pause", "[practice][tempo]") {
    TapTempo taps;
    static_cast<void>(taps.tap(0.0));
    static_cast<void>(taps.tap(500.0));

    CHECK_FALSE(taps.tap(10000.0));
    CHECK(taps.tap(11000.0) == 60.0);
}

TEST_CASE("TapTempo stays within the allowed tempos", "[practice][tempo]") {
    TapTempo taps;
    static_cast<void>(taps.tap(0.0));

    CHECK(taps.tap(10.0) == 300.0);
    CHECK_FALSE(taps.tap(10.0)); // Twice at the same time.
}
