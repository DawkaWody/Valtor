#include "model/history/RigHistory.h"
#include "model/rig/DefaultRig.h"
#include "model/rig/RigController.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <functional>
#include <numbers>
#include <optional>
#include <vector>

using Catch::Matchers::WithinAbs;
using valtor::engine::LfoSetting;
using valtor::engine::ModulatorKind;
using valtor::engine::RigPlayer;
using valtor::tests::TestAudio;
using namespace valtor::model;

namespace {

constexpr auto levelId = "utility.level";
constexpr int knob = 0;
constexpr int blockSize = 64;
constexpr double sampleRate = 48000.0;

/// A rig with one level unit at -10 dB, and a running LFO that may move it.
struct Rig {
    RigPlayer player;
    RigController controller{player};
    InstanceId unit = controller.addUnit(levelId, 0).value();
    int lfo = controller.addModulator(ModulatorKind::lfo).value();

    Rig() {
        controller.prepare(
            {.sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2}
        );
        controller.setParameter(unit, knob, -10.0F);
    }

    [[nodiscard]] std::optional<float> amountOf(InstanceId id) const {
        for (const auto& info : controller.units()) {
            if (info.instanceId == id) {
                return info.modulation[knob].amounts[static_cast<std::size_t>(lfo)];
            }
        }
        return std::nullopt;
    }

    /// Plays a low note without a break and finds the largest bend between
    /// neighbouring samples, where a click stands out.
    float largestBend(int numBlocks) {
        float largest = 0.0F;
        for (int i = 0; i < numBlocks; ++i) {
            TestAudio audio{2, blockSize};
            for (float& sample : audio.channel(0)) {
                sample = 0.3F * static_cast<float>(std::sin(phase));
                phase += 2.0 * std::numbers::pi * 82.4 / sampleRate;
            }
            player.process(audio.block());
            for (const float sample : audio.channel(0)) {
                largest = std::max(largest, std::abs(sample - 2.0F * previous + beforePrevious));
                beforePrevious = previous;
                previous = sample;
            }
        }
        return largest;
    }

    double phase = 0.0;
    float previous = 0.0F;
    float beforePrevious = 0.0F;
};

} // namespace

TEST_CASE("A modulator moves the shown position but not the setting", "[model][modulators]") {
    Rig rig;
    rig.controller.setModulatorParameter(rig.lfo, LfoSetting::phase, 90.0F); // The top of a sine.
    rig.controller.setModulatorParameter(rig.lfo, LfoSetting::rate, 0.02F);

    REQUIRE(rig.controller.setModulation(rig.unit, knob, rig.lfo, 0.1F));
    rig.largestBend(1);

    const auto info = rig.controller.units().front();
    const float set = (60.0F - 10.0F) / 72.0F;
    CHECK(info.parameters[knob] == -10.0F);
    CHECK(info.modulation[knob].isModulated());
    CHECK_THAT(info.modulation[knob].position, WithinAbs(set + 0.1F, 0.001));
    CHECK_THAT(rig.controller.modulators().front().value, WithinAbs(1.0, 0.001));
}

TEST_CASE("Switches and lists can't be modulated", "[model][modulators]") {
    Rig rig;
    const auto cabinet = rig.controller.addUnit("cabinet.openBack1x12", 0).value();
    const auto info = rig.controller.units().front();
    int numKnobs = 0;

    for (std::size_t i = 0; i < info.parameters.size(); ++i) {
        const bool isKnob = info.description->parameters[i].choices.empty();
        const int index = static_cast<int>(i);
        CHECK(rig.controller.setModulation(cabinet, index, rig.lfo, 0.5F) == isKnob);
        numKnobs += isKnob ? 1 : 0;
    }

    CHECK(numKnobs > 0);
    const int switchIndex = static_cast<int>(info.parameters.size());
    CHECK_FALSE(rig.controller.setModulation(cabinet, switchIndex, rig.lfo, 0.5F));
    CHECK_FALSE(rig.controller.setModulation(cabinet, -1, rig.lfo, 0.5F));
    CHECK_FALSE(rig.controller.setModulation(999, 0, rig.lfo, 0.5F));
    CHECK_FALSE(rig.controller.setModulation(cabinet, 0, 5, 0.5F)); // Doesn't exist.
}

TEST_CASE("A rig has a limited number of modulators and targets", "[model][modulators]") {
    Rig rig;

    for (int i = 1; i < valtor::engine::numModulators; ++i) {
        CHECK(rig.controller.addModulator(ModulatorKind::stepSequencer) == i);
    }
    CHECK_FALSE(rig.controller.addModulator(ModulatorKind::lfo).has_value());

    REQUIRE(rig.controller.setModulation(rig.unit, knob, rig.lfo, 0.5F));
    for (int i = 1; i < maximumModulatorTargets; ++i) {
        const auto unit = rig.controller.addUnit(levelId, 0).value();
        CHECK(rig.controller.setModulation(unit, knob, rig.lfo, 0.5F));
    }
    const auto oneTooMany = rig.controller.addUnit(levelId, 0).value();
    CHECK_FALSE(rig.controller.setModulation(oneTooMany, knob, rig.lfo, 0.5F));
    CHECK(rig.controller.setModulation(rig.unit, knob, rig.lfo, 0.7F)); // Only a new amount.
}

TEST_CASE(
    "A removed modulator lets go of its knobs and keeps the others' numbers", "[model][modulators]"
) {
    Rig rig;
    const auto second = rig.controller.addModulator(ModulatorKind::envelopeFollower).value();
    rig.controller.setModulation(rig.unit, knob, rig.lfo, 0.5F);
    rig.controller.setModulation(rig.unit, knob, second, 0.25F);

    rig.controller.removeModulator(rig.lfo);

    const auto modulators = rig.controller.modulators();
    REQUIRE(modulators.size() == 1);
    CHECK(modulators.front().number == second);
    CHECK_FALSE(rig.amountOf(rig.unit).has_value());
    // A new one in its place must not take over the old targets.
    CHECK(rig.controller.addModulator(ModulatorKind::lfo) == rig.lfo);
    CHECK_FALSE(rig.amountOf(rig.unit).has_value());
}

TEST_CASE("Moved and split units keep their modulators", "[model][modulators]") {
    Rig rig;
    rig.controller.addUnit(levelId, 1);
    rig.controller.setModulation(rig.unit, knob, rig.lfo, 0.5F);

    rig.controller.moveUnit(rig.unit, 1);
    CHECK(rig.amountOf(rig.unit) == 0.5F);

    rig.controller.addSplit(rig.unit);
    CHECK(rig.amountOf(rig.unit) == 0.5F);
}

TEST_CASE("Undo brings back a removed unit with its modulators", "[model][modulators]") {
    Rig rig;
    rig.controller.setModulation(rig.unit, knob, rig.lfo, 0.5F);
    RigHistory history;
    history.reset(rig.controller.snapshot());

    rig.controller.removeUnit(rig.unit);
    history.record(rig.controller.snapshot());
    CHECK(rig.controller.state().start.empty());
    rig.controller.restoreSnapshot(history.undo().value());

    CHECK(rig.amountOf(rig.unit) == 0.5F);
}

TEST_CASE("Every edit of a modulator can be undone and redone", "[model][modulators]") {
    Rig rig;
    auto& controller = rig.controller;
    RigHistory history;
    history.reset(controller.snapshot());
    const std::vector<std::function<void()>> edits{
        [&] { controller.addModulator(ModulatorKind::stepSequencer); },
        [&] { controller.setModulation(rig.unit, knob, rig.lfo, 0.5F); },
        [&] { controller.setModulation(rig.unit, knob, rig.lfo, -0.25F); },
        [&] { controller.setModulatorParameter(rig.lfo, LfoSetting::rate, 3.0F); },
        [&] { controller.clearModulation(rig.unit, knob, rig.lfo); },
        [&] { controller.setModulation(rig.unit, knob, rig.lfo, 1.0F); },
        [&] { controller.removeModulator(rig.lfo); },
    };
    std::vector<RigSnapshot> versions{controller.snapshot()};

    for (const auto& edit : edits) {
        edit();
        versions.push_back(controller.snapshot());
        CHECK(versions.back() != versions[versions.size() - 2]);
        history.record(versions.back());
    }

    for (std::size_t i = edits.size(); i > 0; --i) {
        controller.restoreSnapshot(history.undo().value());
        CHECK(controller.snapshot() == versions[i - 1]);
    }
    for (std::size_t i = 1; i < versions.size(); ++i) {
        controller.restoreSnapshot(history.redo().value());
        CHECK(controller.snapshot() == versions[i]);
    }
}

TEST_CASE("Modulators stay the same in every scene", "[model][modulators]") {
    Rig rig;
    rig.controller.setModulation(rig.unit, knob, rig.lfo, 0.5F);

    rig.controller.selectScene(1);
    rig.controller.setParameter(rig.unit, knob, -30.0F);
    rig.controller.setModulation(rig.unit, knob, rig.lfo, 0.2F);
    rig.controller.selectScene(0);

    CHECK(rig.amountOf(rig.unit) == 0.2F);
    CHECK(rig.controller.units().front().parameters[knob] == -10.0F);
}

TEST_CASE("Adding, changing and removing modulators doesn't click", "[model][modulators]") {
    Rig rig;
    auto& controller = rig.controller;
    controller.setModulatorParameter(
        rig.lfo, LfoSetting::shape, static_cast<float>(valtor::engine::LfoShape::square)
    );
    rig.largestBend(100);
    // Turning the knob by hand between the same places is known not to click.
    float byHand = 0.0F;
    for (const float level : {0.8F, -20.8F, 0.8F, -10.0F}) {
        controller.setParameter(rig.unit, knob, level);
        byHand = std::max(byHand, rig.largestBend(100));
    }

    controller.setModulation(rig.unit, knob, rig.lfo, 0.15F);
    float bend = rig.largestBend(100);
    controller.setModulation(rig.unit, knob, rig.lfo, -0.15F);
    bend = std::max(bend, rig.largestBend(100));
    controller.setModulatorParameter(rig.lfo, LfoSetting::phase, 180.0F);
    bend = std::max(bend, rig.largestBend(100));
    controller.removeModulator(rig.lfo);
    bend = std::max(bend, rig.largestBend(100));

    // A jump by this much would bend the sound by about 0.3.
    CHECK(bend < 1.1F * byHand);
    CHECK(byHand < 0.002F);
}

TEST_CASE(
    "The default rig sounds exactly the same after modulators are gone", "[model][modulators]"
) {
    const auto play = [](bool shouldTryModulators) {
        RigPlayer player;
        RigController rig{player};
        rig.restore(defaultRig().units);
        if (shouldTryModulators) {
            const auto lfo = rig.addModulator(ModulatorKind::lfo).value();
            rig.setModulation(rig.units()[2].instanceId, 0, lfo, 0.5F);
            rig.removeModulator(lfo);
        }
        rig.prepare({.sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2});
        std::vector<float> sound;
        for (int i = 0; i < 200; ++i) {
            TestAudio audio{2, blockSize};
            audio.fillWithSine(750.0F, 0.2F, sampleRate); // Whole cycles fit into a block.
            player.process(audio.block());
            sound.insert(sound.end(), audio.channel(1).begin(), audio.channel(1).end());
        }
        return sound;
    };

    CHECK(play(true) == play(false));
}
