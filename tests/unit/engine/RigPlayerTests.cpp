#include "engine/core/RigPlayer.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TestAudio.h"
#include "tests/support/TestUnit.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <thread>

using namespace valtor::engine;
using valtor::tests::AllocationGuard;
using valtor::tests::TestAudio;
using valtor::tests::TestUnit;

namespace {

constexpr int blockSize = 64;
constexpr double sampleRate = 48000.0;
constexpr ProcessSpec spec{
    .sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2
};

std::shared_ptr<UnitSlot> makeSlot(float gain, bool makesStereo = false) {
    auto slot = std::make_shared<UnitSlot>(std::make_unique<TestUnit>(makesStereo));
    slot->setParameter(TestUnit::gain, gain);
    slot->prepare(spec);
    return slot;
}

TestAudio playBlock(RigPlayer& player) {
    TestAudio audio{2, blockSize};
    std::ranges::fill(audio.channel(0), 1.0F);
    player.process(audio.block());
    return audio;
}

} // namespace

TEST_CASE("RigPlayer without units passes mono sound to every channel", "[engine][core]") {
    RigPlayer player;
    player.prepare(sampleRate);

    auto audio = playBlock(player);

    CHECK(audio.channel(0) == std::vector<float>(blockSize, 1.0F));
    CHECK(audio.channel(1) == std::vector<float>(blockSize, 1.0F));
}

TEST_CASE("RigPlayer stays mono until a unit makes the sound stereo", "[engine][core]") {
    auto owned = std::make_unique<TestUnit>();
    const auto& monoUnit = *owned;
    const auto monoSlot = std::make_shared<UnitSlot>(std::move(owned));
    monoSlot->prepare(spec);
    RigPlayer player;
    player.setChain({monoSlot, makeSlot(2.0F, true)}, spec);
    player.prepare(sampleRate);

    auto audio = playBlock(player);

    CHECK(monoUnit.lastChannelCount == 1);
    CHECK(audio.channel(0).back() == 2.0F);
    CHECK(audio.channel(1).back() == -2.0F);
}

TEST_CASE("RigPlayer changes the chain without a click", "[engine][core]") {
    RigPlayer player;
    player.setChain({makeSlot(1.0F)}, spec);
    player.prepare(sampleRate);
    playBlock(player);

    player.setChain({makeSlot(4.0F)}, spec);
    float previous = 1.0F;
    float largestStep = 0.0F;
    for (int i = 0; i < 20; ++i) {
        auto audio = playBlock(player);
        for (const float sample : audio.channel(0)) {
            largestStep = std::max(largestStep, std::abs(sample - previous));
            previous = sample;
        }
    }

    CHECK(previous == 4.0F);
    CHECK(largestStep < 0.02F);
}

TEST_CASE("RigPlayer frees no memory on the audio thread", "[engine][core][realtime]") {
    auto slot = makeSlot(1.0F);
    const std::weak_ptr<UnitSlot> observer = slot;
    RigPlayer player;
    player.setChain({std::move(slot)}, spec);
    player.prepare(sampleRate);
    player.setChain({}, spec);
    TestAudio audio{2, blockSize, 1.0F};

    int allocations = 0;
    for (int i = 0; i < 20; ++i) {
        const AllocationGuard guard;
        player.process(audio.block());
        allocations += guard.allocationCount();
    }
    const bool isKeptByAudioThread = !observer.expired();
    player.setChain({}, spec);

    CHECK(allocations == 0);
    CHECK(isKeptByAudioThread);
    CHECK(observer.expired());
}

TEST_CASE("RigPlayer sets the quality of units in later chains too", "[engine][core]") {
    const auto makeUnit = [](const TestUnit*& observer) {
        auto unit = std::make_unique<TestUnit>();
        observer = unit.get();
        auto slot = std::make_shared<UnitSlot>(std::move(unit));
        slot->prepare(spec);
        return slot;
    };
    const TestUnit* first = nullptr;
    const TestUnit* second = nullptr;
    RigPlayer player;
    const auto firstSlot = makeUnit(first);
    player.setChain({firstSlot}, spec);
    player.prepare(sampleRate);

    player.setQuality(Quality::high);
    playBlock(player);
    CHECK(first->quality == Quality::high);

    player.setChain({firstSlot, makeUnit(second)}, spec);
    for (int i = 0; i < 20; ++i) {
        playBlock(player);
    }
    CHECK(second->quality == Quality::high);
}

TEST_CASE("RigPlayer survives edits while audio runs on another thread", "[engine][core]") {
    RigPlayer player;
    player.prepare(sampleRate);
    std::atomic<bool> shouldStop{false};
    std::atomic<bool> wasAlwaysFinite{true};
    std::thread audioThread{[&] {
        while (!shouldStop) {
            if (!playBlock(player).isFinite()) {
                wasAlwaysFinite = false;
            }
        }
    }};

    for (int i = 0; i < 300; ++i) {
        player.setChain({makeSlot(1.0F), makeSlot(0.5F, i % 2 == 0)}, spec);
    }
    shouldStop = true;
    audioThread.join();

    CHECK(wasAlwaysFinite);
}
