#include "engine/analysis/PeakMeter.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

using valtor::engine::PeakMeter;

TEST_CASE("PeakMeter keeps the highest absolute level until it is read", "[engine][analysis]") {
    PeakMeter meter;
    meter.push(std::array{0.1F, -0.8F, 0.3F});
    meter.push(std::array{0.2F});

    CHECK(meter.takePeak() == 0.8F);
    CHECK(meter.takePeak() == 0.0F);
}
