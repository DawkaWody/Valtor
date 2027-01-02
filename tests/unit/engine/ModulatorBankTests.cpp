#include "engine/core/ParameterPosition.h"
#include "engine/core/RigPlayer.h"
#include "engine/modulators/ModulatorBank.h"
#include "engine/units/UnitRegistry.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TestAudio.h"
#include "tests/support/TestUnit.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using namespace valtor::engine;
using valtor::tests::AllocationGuard;
using valtor::tests::TestAudio;
using valtor::tests::TestUnit;

namespace {

constexpr double sampleRate = 48000.0;
constexpr int longestBlock = 512;
constexpr ProcessSpec spec{
    .sampleRate = sampleRate, .maximumBlockSize = longestBlock, .numChannels = 2
};

std::shared_ptr<UnitSlot> slotWith(std::string_view unitId) {
    auto slot = std::make_shared<UnitSlot>(createUnit(unitId));
    slot->prepare(spec);
    return slot;
}

/// Most kinds of units, in an order that guitarists use.
std::vector<std::shared_ptr<UnitSlot>> typicalUnits() {
    std::vector<std::shared_ptr<UnitSlot>> units;
    for (const auto* id :
         {"drive.midPushOverdrive",
          "amp.sparklingClean",
          "eq.parametric",
          "cabinet.openBack1x12",
          "delay.digital",
          "reverb.room"}) {
        units.push_back(slotWith(id));
    }
    return units;
}

SlotRouting seriesOf(const std::vector<std::shared_ptr<UnitSlot>>& units) {
    SlotRouting routing;
    routing.start = units;
    return routing;
}

/// Plays a note in blocks of one size and returns both channels, one after the other.
template <typename Process>
std::vector<float> playNote(int blockSize, int numSamples, const Process& process) {
    TestAudio guitar{1, numSamples};
    guitar.fillWithSine(110.0F, 0.2F, sampleRate);
    std::vector<float> left;
    std::vector<float> right;
    for (int start = 0; start < numSamples; start += blockSize) {
        const int length = std::min(blockSize, numSamples - start);
        TestAudio audio{2, length};
        std::copy_n(guitar.channel(0).begin() + start, length, audio.channel(0).begin());
        process(audio.block(), start);
        left.insert(left.end(), audio.channel(0).begin(), audio.channel(0).end());
        right.insert(right.end(), audio.channel(1).begin(), audio.channel(1).end());
    }
    left.insert(left.end(), right.begin(), right.end());
    return left;
}

/// Gives the first two knobs of every unit to one modulator of each kind.
void modulate(const std::vector<std::shared_ptr<UnitSlot>>& units, ModulatorBank& bank) {
    bank.add(0, ModulatorKind::lfo);
    bank.setParameter(0, LfoSetting::rate, 5.0F);
    bank.add(1, ModulatorKind::envelopeFollower);
    bank.add(2, ModulatorKind::stepSequencer);
    bank.setParameter(2, SequencerSetting::rate, 20.0F);
    for (const auto& unit : units) {
        for (int knob = 0; knob < 2; ++knob) {
            unit->setModulation(knob, 0, 0.3F);
            unit->setModulation(knob, 1, -0.2F);
            unit->setModulation(knob, 2, 0.2F);
        }
    }
}

/// Moves on without sound and returns the value of the first modulator at the end.
float valueAfter(ModulatorBank& bank, int numSamples) {
    const std::vector<float> silence(static_cast<std::size_t>(numSamples));
    auto rest = std::span<const float>{silence};
    bank.updateIfDue();
    while (!rest.empty()) {
        const auto length =
            std::min(rest.size(), static_cast<std::size_t>(bank.samplesUntilUpdate()));
        bank.advance(rest.first(length));
        rest = rest.subspan(length);
        bank.updateIfDue();
    }
    return bank.values()[0];
}

float largestDifference(const std::vector<float>& first, const std::vector<float>& second) {
    REQUIRE(first.size() == second.size());
    float largest = 0.0F;
    for (std::size_t i = 0; i < first.size(); ++i) {
        largest = std::max(largest, std::abs(first[i] - second[i]));
    }
    return largest;
}

} // namespace

TEST_CASE("A rig without modulators sounds exactly like its units alone", "[engine][modulators]") {
    constexpr int blockSize = 128;
    const auto plainUnits = typicalUnits();
    RigChain chain{seriesOf(typicalUnits()), spec, nullptr, std::make_shared<ModulatorBank>()};

    // The units one after the other, as rigs were played before there were modulators.
    const auto expected = playNote(blockSize, 24000, [&plainUnits](AudioBlock block, int) {
        int activeChannels = 1;
        for (const auto& unit : plainUnits) {
            if (unit->description().makesStereo && activeChannels == 1) {
                std::ranges::copy(block.channel(0), block.channel(1).begin());
                activeChannels = 2;
            }
            unit->process(block.firstChannels(activeChannels));
        }
        if (activeChannels == 1) {
            std::ranges::copy(block.channel(0), block.channel(1).begin());
        }
    });
    const auto sound =
        playNote(blockSize, 24000, [&chain](AudioBlock block, int) { chain.process(block); });

    CHECK(sound == expected);
}

TEST_CASE("The block size doesn't change the sound of modulators", "[engine][modulators]") {
    const auto play = [](int blockSize) {
        const auto units = typicalUnits();
        const auto bank = std::make_shared<ModulatorBank>();
        bank->prepare(sampleRate);
        modulate(units, *bank);
        bank->setParameter(0, LfoSetting::sync, 1.0F);
        RigChain chain{seriesOf(units), spec, nullptr, bank};
        return playNote(blockSize, 24000, [&chain](AudioBlock block, int start) {
            chain.process(
                block, {.beatsPerMinute = 130.0, .beat = start * 130.0 / 60.0 / sampleRate}
            );
        });
    };
    const auto expected = play(64);
    const int blockSize = GENERATE(1, 17, 50, 128, longestBlock);
    CAPTURE(blockSize);

    CHECK(largestDifference(play(blockSize), expected) < 1e-4F);
}

TEST_CASE("Modulators really change the sound", "[engine][modulators]") {
    const auto units = typicalUnits();
    const auto bank = std::make_shared<ModulatorBank>();
    bank->prepare(sampleRate);
    modulate(units, *bank);
    RigChain modulated{seriesOf(units), spec, nullptr, bank};
    RigChain plain{seriesOf(typicalUnits()), spec};

    const auto first =
        playNote(64, 24000, [&](AudioBlock block, int) { modulated.process(block); });
    const auto second = playNote(64, 24000, [&](AudioBlock block, int) { plain.process(block); });

    CHECK(largestDifference(first, second) > 0.01F);
}

TEST_CASE("Modulators never allocate or break the sound", "[engine][modulators]") {
    const auto units = typicalUnits();
    const auto bank = std::make_shared<ModulatorBank>();
    bank->prepare(sampleRate);
    RigPlayer player;
    player.setChain(seriesOf(units), spec, nullptr, bank);
    player.prepare(sampleRate);
    TestAudio audio{2, longestBlock};
    int allocations = 0;
    bool isFinite = true;

    for (int i = 0; i < 60; ++i) {
        audio.fillWithSine(110.0F, 1.0F, sampleRate);
        const AllocationGuard guard;
        if (i == 10) {
            modulate(units, *bank);
        } else if (i == 20) {
            player.setSongTime(
                {.beatsPerMinute = std::numeric_limits<double>::quiet_NaN(),
                 .beat = std::numeric_limits<double>::infinity()}
            );
            bank->setParameter(0, LfoSetting::sync, 1.0F);
        } else if (i == 30) {
            player.setSongTime({.beatsPerMinute = -5.0, .beat = -1e300});
        } else if (i == 40) {
            bank->remove(0);
        } else if (i == 50) {
            bank->remove(1);
            bank->remove(2);
        }
        player.process(audio.block());
        allocations += guard.allocationCount();
        isFinite = isFinite && audio.isFinite();
    }

    CHECK(allocations == 0);
    CHECK(isFinite);
}

TEST_CASE(
    "Modulators move a knob around its setting and stop at its ends", "[engine][modulators]"
) {
    const auto unit = std::make_shared<UnitSlot>(std::make_unique<TestUnit>());
    unit->prepare(spec);
    unit->setParameter(TestUnit::gain, 7.0F);
    const auto amount = GENERATE(0.2F, -0.3F, 1.0F, -1.0F);
    CAPTURE(amount);
    TestAudio audio{1, 32, 1.0F};

    unit->setModulation(TestUnit::gain, 2, amount);
    unit->applyModulators({0.0F, 0.0F, 1.0F});
    unit->process(audio.block());

    CHECK_THAT(
        audio.channel(0)[0], WithinAbs(std::clamp(7.0F + 10.0F * amount, 0.0F, 10.0F), 1e-4)
    );
    CHECK(unit->parameter(TestUnit::gain) == 7.0F);
}

TEST_CASE("Several modulators on one knob add up", "[engine][modulators]") {
    const auto unit = std::make_shared<UnitSlot>(std::make_unique<TestUnit>());
    unit->prepare(spec);
    unit->setParameter(TestUnit::gain, 5.0F);
    unit->setModulation(TestUnit::gain, 0, 0.3F);
    unit->setModulation(TestUnit::gain, 1, -0.2F);
    TestAudio audio{1, 32, 1.0F};

    unit->applyModulators({1.0F, 0.5F});
    unit->process(audio.block());

    CHECK_THAT(audio.channel(0)[0], WithinAbs(7.0, 1e-4));
}

TEST_CASE("Modulators move logarithmic knobs by equal ratios", "[engine][modulators]") {
    constexpr ParameterDescription frequency{
        .id = "frequency",
        .name = "Frequency",
        .unitOfMeasure = "Hz",
        .minimum = 100.0F,
        .maximum = 10000.0F,
        .defaultValue = 1000.0F,
        .scale = ParameterScale::logarithmic,
    };

    CHECK_THAT(movedValue(frequency, 1000.0F, 0.25F), WithinAbs(3162.3, 1.0));
    CHECK_THAT(movedValue(frequency, 1000.0F, -0.25F), WithinAbs(316.23, 0.1));
    CHECK(movedValue(frequency, 333.3F, 0.0F) == 333.3F);
}

TEST_CASE("A removed modulator leaves the knob exactly where it was set", "[engine][modulators]") {
    const auto unit = std::make_shared<UnitSlot>(std::make_unique<TestUnit>());
    unit->prepare(spec);
    unit->setParameter(TestUnit::gain, 1.2345F);
    const auto bank = std::make_shared<ModulatorBank>();
    bank->prepare(sampleRate);
    bank->add(0, ModulatorKind::lfo);
    bank->setParameter(0, LfoSetting::shape, static_cast<float>(LfoShape::square));
    unit->setModulation(TestUnit::gain, 0, 0.5F);
    RigChain chain{{unit}, spec, nullptr, bank};
    TestAudio audio{2, 64, 1.0F};
    chain.process(audio.block());
    REQUIRE(audio.channel(0)[0] != 1.2345F);

    const bool shouldRemoveTarget = GENERATE(true, false);
    if (shouldRemoveTarget) {
        unit->setModulation(TestUnit::gain, 0, std::nullopt);
    } else {
        bank->remove(0);
    }
    audio.fill(1.0F);
    chain.process(audio.block());

    CHECK(audio.channel(0)[63] == 1.2345F);
}

TEST_CASE("A new chain forgets movements from the one before", "[engine][modulators]") {
    const auto unit = std::make_shared<UnitSlot>(std::make_unique<TestUnit>());
    unit->prepare(spec);
    unit->setModulation(TestUnit::gain, 0, 0.5F);
    unit->applyModulators({1.0F});
    unit->setModulation(TestUnit::gain, 0, std::nullopt);
    RigChain chain{{unit}, spec, nullptr, std::make_shared<ModulatorBank>()};
    TestAudio audio{2, 64, 1.0F};

    chain.process(audio.block());

    CHECK(audio.channel(0)[0] == 1.0F);
}

TEST_CASE("An LFO in time with the song follows its position", "[engine][modulators]") {
    ModulatorBank bank;
    bank.prepare(sampleRate);
    bank.add(0, ModulatorKind::lfo);
    bank.setParameter(0, LfoSetting::shape, static_cast<float>(LfoShape::rampUp));
    bank.setParameter(0, LfoSetting::sync, 1.0F); // One cycle per beat.

    bank.startBlock({.beatsPerMinute = 120.0, .beat = 17.25});
    bank.updateIfDue();
    const float atStart = bank.values()[0];
    const float quarterBeatLater = valueAfter(bank, 6000);

    CHECK_THAT(atStart, WithinAbs(-0.5, 1e-4));
    CHECK_THAT(quarterBeatLater, WithinAbs(0.0, 0.01));
}

TEST_CASE("Modulators keep counting at the tempo while no song plays", "[engine][modulators]") {
    ModulatorBank bank;
    bank.prepare(sampleRate);
    bank.add(0, ModulatorKind::lfo);
    bank.setParameter(0, LfoSetting::shape, static_cast<float>(LfoShape::rampUp));
    bank.setParameter(0, LfoSetting::sync, 1.0F);

    bank.startBlock({.beatsPerMinute = 60.0, .beat = std::nullopt});

    CHECK_THAT(valueAfter(bank, 12000), WithinAbs(-0.5, 0.01));
}

TEST_CASE("The phase of an LFO shifts its cycle", "[engine][modulators]") {
    ModulatorBank bank;
    bank.prepare(sampleRate);
    bank.add(0, ModulatorKind::lfo);
    bank.setParameter(0, LfoSetting::phase, 90.0F);

    bank.updateIfDue();

    CHECK_THAT(bank.values()[0], WithinAbs(1.0, 1e-5));
}

TEST_CASE("Values of modulators are clamped to their range", "[engine][modulators]") {
    ModulatorBank bank;
    bank.add(3, ModulatorKind::lfo);

    bank.setParameter(3, LfoSetting::rate, 1000.0F);

    CHECK(bank.parameter(3, LfoSetting::rate) == 20.0F);
    CHECK(bank.kindAt(3) == ModulatorKind::lfo);
    CHECK_FALSE(bank.kindAt(2).has_value());
}

TEST_CASE("A hard LFO on a level moves without zipper noise", "[engine][modulators]") {
    const auto unit = slotWith("utility.level");
    const auto bank = std::make_shared<ModulatorBank>();
    bank->prepare(sampleRate);
    bank->add(0, ModulatorKind::lfo);
    bank->setParameter(
        0, LfoSetting::shape, static_cast<float>(GENERATE(LfoShape::sine, LfoShape::square))
    );
    bank->setParameter(0, LfoSetting::rate, 8.0F);
    unit->setModulation(0, 0, 0.5F);
    unit->setParameter(0, -20.0F);
    RigChain chain{{unit}, spec, nullptr, bank};
    TestAudio audio{2, 48000, 0.5F}; // A constant, so that every step stands out.

    float largestStep = 0.0F;
    float lowest = 1.0F;
    float highest = 0.0F;
    float previous = 0.0F;
    const auto sound = playNote(128, 48000, [&](AudioBlock block, int start) {
        std::ranges::fill(block.channel(0), 0.5F);
        chain.process(block);
        for (const float sample : block.channel(0)) {
            if (start > 0) {
                largestStep = std::max(largestStep, std::abs(sample - previous));
                lowest = std::min(lowest, sample);
                highest = std::max(highest, sample);
            }
            previous = sample;
        }
    });

    CHECK(highest > 4.0F * lowest);
    // No faster than a knob that somebody turns all the way at once.
    CHECK(largestStep <= highest / 960.0F * 1.01F);
}

TEST_CASE("No knob of any unit makes zipper noise when modulated", "[engine][modulators][slow]") {
    const auto factories = allUnitFactories();
    const auto index = GENERATE_COPY(range(std::size_t{0}, factories.size()));
    const auto parameters = factories[index]()->description().parameters;
    // So low that clean units leave nothing in the range where noise is looked for.
    const auto noiseWith = [&](int knob, float position, float amount) {
        const auto unit = std::make_shared<UnitSlot>(factories[index]());
        unit->setParameter(
            knob, valueAtPosition(parameters[static_cast<std::size_t>(knob)], position)
        );
        unit->prepare(spec);
        const auto bank = std::make_shared<ModulatorBank>();
        bank->prepare(sampleRate);
        bank->add(0, ModulatorKind::lfo);
        bank->setParameter(0, LfoSetting::rate, 3.0F);
        unit->setModulation(knob, 0, amount);
        RigChain chain{{unit}, spec, nullptr, bank};
        TestAudio audio{2, 48000};
        audio.fillWithSine(55.0F, 0.1F, sampleRate);
        for (int start = 0; start < 48000; start += 128) {
            chain.process(audio.block().section(start, std::min(128, 48000 - start)));
        }
        const auto settled = valtor::tests::section(audio.channel(0), 0.3, 1.0, sampleRate);
        return valtor::tests::peakAbove(settled, 5000.0, sampleRate);
    };

    for (int knob = 0; knob < static_cast<int>(parameters.size()); ++knob) {
        const auto& parameter = parameters[static_cast<std::size_t>(knob)];
        if (!canBeModulated(parameter)) {
            continue;
        }
        CAPTURE(factories[index]()->description().id, parameter.id);
        float still = 0.0F;
        for (const float position : {0.2F, 0.35F, 0.5F, 0.65F, 0.8F}) {
            still = std::max(still, noiseWith(knob, position, 0.0F));
        }
        CHECK(noiseWith(knob, 0.5F, 0.3F) < std::max(1e-4F, 1.2F * still));
    }
}
