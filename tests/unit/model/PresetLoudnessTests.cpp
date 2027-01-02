#include "model/library/BuiltInPresets.h"
#include "model/rig/RigController.h"
#include "tests/support/PluckedStrings.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using valtor::engine::RigPlayer;
using valtor::tests::loudnessDb;
using valtor::tests::pluckedStrings;
using valtor::tests::TestAudio;
using namespace valtor::model;

namespace {

constexpr double sampleRate = 48000.0;
constexpr int blockSize = 64;

double loudnessOf(const RigUnits& units) {
    RigPlayer player;
    RigController rig{player};
    rig.restore(units);
    rig.prepare({.sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2});

    const auto& riff = pluckedStrings();
    std::vector<float> output;
    output.reserve(riff.size());
    TestAudio audio{2, blockSize};
    for (std::size_t start = 0; start + blockSize <= riff.size(); start += blockSize) {
        std::copy_n(&riff[start], blockSize, audio.channel(0).begin());
        player.process(audio.block());
        output.insert(output.end(), audio.channel(0).begin(), audio.channel(0).end());
    }
    return loudnessDb(output);
}

} // namespace

TEST_CASE("Built-in presets are about equally loud", "[model][preset]") {
    const auto presets = builtInPresets();
    const double reference = loudnessOf(presets.front().units);

    for (const auto& preset : presets) {
        const double difference = loudnessOf(preset.units) - reference;
        CAPTURE(preset.name, difference);
        CHECK(std::abs(difference) < 1.5);
    }
}
