#include "model/library/BuiltInPresets.h"
#include "tests/support/RiffLoudness.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace valtor::model;
using valtor::tests::guitarRiff;
using valtor::tests::loudnessDb;

TEST_CASE("Built-in presets are about equally loud", "[model][preset]") {
    const auto riff = guitarRiff();
    const auto presets = builtInPresets();
    const double reference = loudnessDb(presets.front().units, riff);

    for (const auto& preset : presets) {
        const double difference = loudnessDb(preset.units, riff) - reference;
        CAPTURE(preset.name, difference);
        CHECK(std::abs(difference) < 1.5);
    }
}
