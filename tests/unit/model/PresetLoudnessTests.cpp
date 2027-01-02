#include "model/library/BuiltInPresets.h"
#include "tests/support/RiffLoudness.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace valtor::model;
using valtor::tests::rigLoudnessDb;

TEST_CASE("Built-in presets are about equally loud", "[model][preset]") {
    const auto presets = builtInPresets();
    const double reference = rigLoudnessDb(presets.front().units);

    for (const auto& preset : presets) {
        const double difference = rigLoudnessDb(preset.units) - reference;
        CAPTURE(preset.name, difference);
        CHECK(std::abs(difference) < 1.5);
    }
}
