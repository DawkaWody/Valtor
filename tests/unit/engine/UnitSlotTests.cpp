#include "engine/core/UnitSlot.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/LateUnit.h"
#include "tests/support/TestAudio.h"
#include "tests/support/TestUnit.h"

#include <catch2/catch_test_macros.hpp>

using namespace valtor::engine;
using valtor::tests::AllocationGuard;
using valtor::tests::LateUnit;
using valtor::tests::TestAudio;
using valtor::tests::TestUnit;

namespace {

constexpr int blockSize = 64;
constexpr ProcessSpec spec{.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 2};

/// Adds an echo that fades slowly.
class EchoUnit final : public Unit {
public:
    [[nodiscard]] const UnitDescription& description() const noexcept override {
        static constexpr UnitDescription echoDescription{
            .id = "test.echo",
            .name = "Echo",
            .category = UnitCategory::delay,
            .soundHint = "",
            .circuitHint = "",
            .tags = {},
            .parameters = {},
            .longestEchoGapSeconds = 0.05F,
        };
        return echoDescription;
    }

    void prepare(const ProcessSpec& /*spec*/) override {}

    void reset() noexcept override { echo = 0.0F; }

    void setParameter(int /*index*/, float /*value*/) noexcept override {}

    void process(AudioBlock block) noexcept override {
        ++processCount;
        for (std::size_t i = 0; i < static_cast<std::size_t>(block.numSamples()); ++i) {
            echo = std::max(echo * 0.9995F, 0.5F * block.channel(0)[i]);
            for (int channel = 0; channel < block.numChannels(); ++channel) {
                block.channel(channel)[i] += echo;
            }
        }
    }

    int processCount = 0;

private:
    float echo = 0.0F;
};

/// Plays constant sound for long enough to finish any fade. Returns the largest
/// step between neighbouring samples and the last sample.
struct PlayResult {
    float largestStep = 0.0F;
    float lastSample = 0.0F;
};

PlayResult play(UnitSlot& slot, float previous) {
    PlayResult result{.lastSample = previous};
    for (int i = 0; i < 20; ++i) {
        TestAudio audio{2, blockSize, 1.0F};
        slot.process(audio.block());
        for (const float sample : audio.channel(0)) {
            const float step = std::abs(sample - result.lastSample);
            result.largestStep = std::max(result.largestStep, step);
            result.lastSample = sample;
        }
    }
    return result;
}

} // namespace

TEST_CASE("UnitSlot starts with its settings applied", "[engine][core]") {
    UnitSlot slot{std::make_unique<TestUnit>()};
    slot.setParameter(TestUnit::gain, 3.0F);
    slot.prepare(spec);
    TestAudio audio{2, blockSize, 1.0F};

    slot.process(audio.block());

    CHECK(audio.channel(0).front() == 3.0F);
}

TEST_CASE("UnitSlot fades smoothly in and out of bypass", "[engine][core]") {
    UnitSlot slot{std::make_unique<TestUnit>()};
    slot.setParameter(TestUnit::gain, 3.0F);
    slot.prepare(spec);

    slot.setBypassed(true);
    const auto off = play(slot, 3.0F);
    slot.setBypassed(false);
    const auto on = play(slot, 1.0F);

    CHECK(off.lastSample == 1.0F);
    CHECK(off.largestStep < 0.01F);
    CHECK(on.lastSample == 3.0F);
    CHECK(on.largestStep < 0.01F);
}

TEST_CASE("UnitSlot saves work while bypassed and resets when switched on", "[engine][core]") {
    auto owned = std::make_unique<TestUnit>();
    const auto& unit = *owned;
    UnitSlot slot{std::move(owned)};
    slot.setBypassed(true);
    slot.prepare(spec);
    const int resetsBefore = unit.resetCount;

    play(slot, 1.0F);
    const int processedWhileBypassed = unit.processCount;
    slot.setBypassed(false);
    play(slot, 1.0F);

    CHECK(processedWhileBypassed == 0);
    CHECK(unit.resetCount == resetsBefore + 1);
}

TEST_CASE("UnitSlot is equally late when bypassed", "[engine][core]") {
    UnitSlot slot{std::make_unique<LateUnit>(5)};
    slot.setBypassed(true);
    slot.prepare(spec);
    TestAudio audio{2, blockSize};
    audio.channel(1).front() = 1.0F;

    slot.process(audio.block());

    std::vector<float> expected(blockSize, 0.0F);
    expected[5] = 1.0F;
    CHECK(audio.channel(1) == expected);
}

TEST_CASE("UnitSlot keeps settings for every scene", "[engine][core][scenes]") {
    const auto selection = std::make_shared<SceneSelection>();
    UnitSlot slot{std::make_unique<TestUnit>(), selection};
    slot.setParameter(TestUnit::gain, 3.0F);
    slot.setParameterIn(1, TestUnit::gain, 5.0F);
    slot.setBypassedIn(2, true);
    slot.prepare(spec);
    selection->setUsed(1, true);
    selection->setUsed(2, true);

    CHECK(play(slot, 3.0F).lastSample == 3.0F);
    selection->select(1);
    CHECK(play(slot, 3.0F).lastSample == 5.0F);
    selection->select(2);
    CHECK(play(slot, 5.0F).lastSample == 1.0F);
}

TEST_CASE("Empty scenes can't be selected", "[engine][core][scenes]") {
    SceneSelection selection;

    CHECK_FALSE(selection.select(1));
    CHECK_FALSE(selection.select(-1));
    CHECK_FALSE(selection.select(numScenes));
    CHECK(selection.selected() == 0);
}

TEST_CASE("UnitSlot lets echoes ring out and then saves work", "[engine][core]") {
    auto owned = std::make_unique<EchoUnit>();
    const auto& unit = *owned;
    UnitSlot slot{std::move(owned)};
    slot.prepare(spec);
    const auto on = play(slot, 1.0F);
    REQUIRE(on.lastSample == 1.5F);

    slot.setBypassed(true);
    const auto off = play(slot, 1.5F);
    CHECK(off.largestStep < 0.01F);
    CHECK(off.lastSample > 1.0F);

    for (int i = 0; i < 20; ++i) {
        play(slot, 1.0F);
    }
    const int processed = unit.processCount;
    CHECK(play(slot, 1.0F).lastSample == 1.0F);
    CHECK(unit.processCount == processed);
}

TEST_CASE("UnitSlot does not allocate while processing", "[engine][core][realtime]") {
    UnitSlot slot{std::make_unique<TestUnit>()};
    slot.prepare(spec);
    TestAudio audio{2, blockSize, 1.0F};

    const AllocationGuard guard;
    slot.setParameter(TestUnit::gain, 2.0F);
    slot.setBypassed(true);
    slot.process(audio.block());
    const int allocations = guard.allocationCount();

    CHECK(allocations == 0);
}
