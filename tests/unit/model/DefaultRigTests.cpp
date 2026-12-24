#include "model/rig/DefaultRig.h"
#include "model/rig/RigController.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using valtor::engine::RigPlayer;
using valtor::tests::AllocationGuard;
using valtor::tests::TestAudio;
using namespace valtor::model;

namespace {

constexpr int blockSize = 64;

/// A sawtooth wave has all harmonics, like a plucked string. A single tone would
/// say little, because amps and cabinets treat each frequency differently.
void fillWithSawtooth(TestAudio& audio, int firstSample, double sampleRate) {
    constexpr double frequency = 110.0;
    constexpr double amplitude = 0.25;
    for (int i = 0; i < blockSize; ++i) {
        const double cycles = (firstSample + i) * frequency / sampleRate;
        const double phase = cycles - std::floor(cycles);
        audio.channel(0)[static_cast<std::size_t>(i)] =
            static_cast<float>(amplitude * (2.0 * phase - 1.0));
    }
}

} // namespace

TEST_CASE("The default rig uses only units that exist", "[model][rig]") {
    RigPlayer player;
    RigController rig{player};

    rig.restore(defaultRig().units);

    CHECK(rig.units().size() == defaultRig().units.start.size());
}

TEST_CASE("The default rig plays at a sensible level without allocating", "[model][rig]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    const bool areAllUnitsOn = GENERATE(false, true);
    CAPTURE(sampleRate, areAllUnitsOn);
    RigPlayer player;
    RigController rig{player};
    rig.restore(defaultRig().units);
    if (areAllUnitsOn) {
        for (const auto& unit : rig.units()) {
            rig.setBypassed(unit.instanceId, false);
        }
    }
    rig.prepare({.sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2});

    bool isFinite = true;
    int allocations = 0;
    float peak = 0.0F;
    const int numBlocks = static_cast<int>(0.5 * sampleRate / blockSize);
    for (int i = 0; i < numBlocks; ++i) {
        TestAudio audio{2, blockSize};
        fillWithSawtooth(audio, i * blockSize, sampleRate);
        {
            const AllocationGuard guard;
            player.process(audio.block());
            allocations += guard.allocationCount();
        }
        isFinite = isFinite && audio.isFinite();
        peak = std::max(peak, audio.peak());
    }

    CHECK(isFinite);
    CHECK(allocations == 0);
    CHECK(peak > 0.1F);
    CHECK(peak < 1.5F);
}
