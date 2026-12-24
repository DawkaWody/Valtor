#include "engine/core/RigChain.h"
#include "engine/units/utility/PathMixUnit.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/LateUnit.h"
#include "tests/support/TestAudio.h"
#include "tests/support/TestUnit.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace valtor::engine;
using Catch::Matchers::WithinAbs;
using valtor::tests::AllocationGuard;
using valtor::tests::LateUnit;
using valtor::tests::TestAudio;
using valtor::tests::TestUnit;

namespace {

constexpr int blockSize = 64;
constexpr ProcessSpec spec{.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 2};

using Slot = std::shared_ptr<UnitSlot>;

Slot prepared(std::unique_ptr<Unit> unit, int numChannels = 2) {
    auto slot = std::make_shared<UnitSlot>(std::move(unit));
    slot->prepare({spec.sampleRate, blockSize, numChannels});
    return slot;
}

Slot gainOf(float gain, int numChannels = 2) {
    auto slot = std::make_shared<UnitSlot>(std::make_unique<TestUnit>());
    slot->setParameter(TestUnit::gain, gain);
    slot->prepare({spec.sampleRate, blockSize, numChannels});
    return slot;
}

/// A mix that changes nothing, unless it is panned.
Slot mix(int path, float pan = 0.0F, int numChannels = 2) {
    auto slot = std::make_shared<UnitSlot>(std::make_unique<PathMixUnit>(path));
    slot->setParameter(PathMixUnit::level, 0.0F);
    slot->setParameter(PathMixUnit::pan, pan);
    slot->prepare({spec.sampleRate, blockSize, numChannels});
    return slot;
}

SlotRouting splitRig(std::vector<Slot> first, std::vector<Slot> second) {
    SlotRouting rig;
    Split<Slot> split;
    split.paths[0] = {.units = std::move(first), .mix = mix(0)};
    split.paths[1] = {.units = std::move(second), .mix = mix(1)};
    rig.splits.push_back(std::move(split));
    return rig;
}

/// Plays a click and returns what comes out of the first channel.
std::vector<float> playClick(RigChain& chain) {
    TestAudio audio{2, blockSize};
    audio.channel(0).front() = 1.0F;
    chain.process(audio.block());
    return audio.channel(0);
}

} // namespace

TEST_CASE("RigChain gives both paths the same sound and adds them", "[engine][core]") {
    auto rig = splitRig({gainOf(2.0F)}, {gainOf(3.0F), gainOf(10.0F)});
    rig.start = {gainOf(0.5F)};
    rig.splits[0].after = {gainOf(0.1F)};
    RigChain chain{rig, spec};
    TestAudio audio{2, blockSize};
    std::ranges::fill(audio.channel(0), 1.0F);

    chain.process(audio.block());

    CHECK_THAT(audio.channel(0).back(), WithinAbs(1.6, 1e-5));
    CHECK_THAT(audio.channel(1).back(), WithinAbs(1.6, 1e-5));
}

TEST_CASE("RigChain keeps paths that are panned apart separate", "[engine][core]") {
    auto rig = splitRig({gainOf(1.0F)}, {gainOf(0.5F)});
    rig.splits[0].paths[0].mix = mix(0, -100.0F);
    rig.splits[0].paths[1].mix = mix(1, 100.0F);
    RigChain chain{rig, spec};
    TestAudio audio{2, blockSize};
    std::ranges::fill(audio.channel(0), 1.0F);

    chain.process(audio.block());

    CHECK_THAT(audio.channel(0).back(), WithinAbs(1.4142, 1e-4));
    CHECK_THAT(audio.channel(1).back(), WithinAbs(0.7071, 1e-4));
}

TEST_CASE("RigChain aligns paths with different delays", "[engine][core]") {
    const bool isFirstPathLate = GENERATE(true, false);
    const bool isBypassed = GENERATE(true, false);
    CAPTURE(isFirstPathLate, isBypassed);
    const auto late = std::make_shared<UnitSlot>(std::make_unique<LateUnit>(7));
    late->setBypassed(isBypassed);
    late->prepare(spec);
    auto rig = isFirstPathLate ? splitRig({late}, {}) : splitRig({}, {late});
    rig.start = {prepared(std::make_unique<LateUnit>(2))};
    rig.splits[0].after = {prepared(std::make_unique<LateUnit>(1))};
    RigChain chain{rig, spec};

    const auto output = playClick(chain);

    std::vector<float> expected(blockSize, 0.0F);
    expected[10] = 2.0F;
    CHECK(chain.latencySamples() == 10);
    CHECK(output == expected);
}

TEST_CASE("RigChain plays several splits one after another", "[engine][core]") {
    auto rig = splitRig({}, {});
    rig.splits.push_back(splitRig({gainOf(3.0F)}, {}).splits[0]);
    RigChain chain{rig, spec};

    CHECK(playClick(chain).front() == 8.0F);
}

TEST_CASE("RigChain splits a mono output without panning", "[engine][core]") {
    SlotRouting rig;
    Split<Slot> split;
    split.paths[0] = {.units = {gainOf(2.0F, 1)}, .mix = mix(0, -100.0F, 1)};
    split.paths[1] = {.units = {}, .mix = mix(1, 100.0F, 1)};
    rig.splits.push_back(split);
    RigChain chain{rig, {spec.sampleRate, blockSize, 1}};
    TestAudio audio{1, blockSize, 1.0F};

    chain.process(audio.block());

    CHECK(audio.channel(0).back() == 3.0F);
}

TEST_CASE("RigChain does not allocate for blocks of any size", "[engine][core][realtime]") {
    const int size = GENERATE(0, 1, 17, blockSize);
    RigChain chain{splitRig({prepared(std::make_unique<LateUnit>(5))}, {gainOf(2.0F)}), spec};
    TestAudio audio{2, size, 0.5F};

    int allocations = 0;
    {
        const AllocationGuard guard;
        chain.process(audio.block());
        chain.applyAutomation(3, 0.5F);
        allocations = guard.allocationCount();
    }

    CHECK(allocations == 0);
    CHECK(audio.isFinite());
}
