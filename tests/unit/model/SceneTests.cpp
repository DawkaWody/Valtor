#include "model/history/RigHistory.h"
#include "model/library/Preset.h"
#include "model/rig/DefaultRig.h"
#include "model/rig/RigController.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <numbers>

using valtor::engine::numScenes;
using valtor::engine::RigPlayer;
using valtor::tests::AllocationGuard;
using valtor::tests::TestAudio;
using namespace valtor::model;

namespace {

constexpr auto levelId = "utility.level";
constexpr int knob = 0;
constexpr int blockSize = 64;
constexpr double sampleRate = 48000.0;

/// A rig with one level unit at -10 dB in the first scene.
struct Rig {
    RigPlayer player;
    RigController controller{player};
    InstanceId unit = controller.addUnit(levelId, 0).value();

    Rig() {
        controller.prepare(
            {.sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2}
        );
        controller.setParameter(unit, knob, -10.0F);
    }

    [[nodiscard]] float level() const { return controller.units().front().parameters.front(); }

    [[nodiscard]] bool isOff() const { return controller.units().front().isBypassed; }
};

/// Plays a low note without a break and finds the largest bend between
/// neighbouring samples, where a click stands out.
class NotePlayer {
public:
    explicit NotePlayer(RigPlayer& rigPlayer)
        : player(rigPlayer) {}

    float largestBend(int numBlocks) {
        float largest = 0.0F;
        for (int i = 0; i < numBlocks; ++i) {
            TestAudio audio{2, blockSize};
            for (float& sample : audio.channel(0)) {
                sample = 0.3F * static_cast<float>(std::sin(phase));
                phase += 2.0 * std::numbers::pi * 82.4 / sampleRate;
            }
            player.process(audio.block());
            for (const float sample : audio.channel(1)) {
                largest = std::max(largest, std::abs(sample - 2.0F * last + beforeLast));
                beforeLast = std::exchange(last, sample);
                peak = std::max(peak, std::abs(sample));
            }
        }
        return largest;
    }

    [[nodiscard]] float loudest() const { return peak; }

private:
    RigPlayer& player;
    double phase = 0.0;
    float last = 0.0F;
    float beforeLast = 0.0F;
    float peak = 0.0F;
};

} // namespace

TEST_CASE("An empty scene starts as a copy and then has its own settings", "[model][scenes]") {
    Rig rig;

    CHECK(rig.controller.selectScene(2));
    CHECK(rig.level() == -10.0F);
    rig.controller.setParameter(rig.unit, knob, 3.0F);
    rig.controller.setBypassed(rig.unit, true);

    CHECK_FALSE(rig.controller.selectScene(0));
    CHECK(rig.level() == -10.0F);
    CHECK_FALSE(rig.isOff());
    CHECK_FALSE(rig.controller.selectScene(2));
    CHECK(rig.level() == 3.0F);
    CHECK(rig.isOff());
    CHECK(rig.controller.scenes().selected == 2);
    CHECK_FALSE(rig.controller.scenes().isUsed(1));
}

TEST_CASE("Scenes that don't exist are ignored", "[model][scenes]") {
    Rig rig;
    const int scene = GENERATE(-1, numScenes, 1000);

    CHECK_FALSE(rig.controller.selectScene(scene));
    rig.controller.copySceneTo(scene);
    rig.controller.renameScene(scene, "x");

    CHECK(rig.controller.scenes() == SceneList{});
}

TEST_CASE("Copying a scene replaces the other but keeps its name", "[model][scenes]") {
    Rig rig;
    rig.controller.selectScene(1);
    rig.controller.setParameter(rig.unit, knob, 3.0F);
    rig.controller.renameScene(1, "Solo");
    rig.controller.selectScene(0);

    rig.controller.copySceneTo(1);

    CHECK(rig.controller.scenes().selected == 0);
    CHECK(rig.controller.scenes().names[1] == "Solo");
    rig.controller.selectScene(1);
    CHECK(rig.level() == -10.0F);
}

TEST_CASE("Scene names are shortened without breaking a character", "[model][scenes]") {
    std::string longName = "a";
    for (int i = 0; i < 100; ++i) {
        longName += "ż";
    }

    const auto name = cleanSceneName(longName);

    CHECK(name.size() == 79);
    CHECK(longName.starts_with(name));
    CHECK(cleanSceneName("So\nlo\t") == "Solo");
}

TEST_CASE("Units belong to all scenes", "[model][scenes]") {
    Rig rig;
    rig.controller.selectScene(1);

    const auto added = rig.controller.addUnit(levelId, 1).value();
    rig.controller.setParameter(added, knob, 5.0F);
    rig.controller.selectScene(0);

    const auto units = rig.controller.units();
    REQUIRE(units.size() == 2);
    CHECK_FALSE(units[1].isBypassed);
    CHECK(units[1].parameters.front() == 0.0F); // The default.
}

TEST_CASE("The level and pan of a path change with the scene", "[model][scenes][split]") {
    Rig rig;
    const auto mix = rig.controller.addSplit(rig.unit).value();
    const auto panOf = [&rig] { return rig.controller.layout().splits[0].paths[1].mix.parameters; };
    const auto before = panOf();

    rig.controller.selectScene(1);
    rig.controller.setParameter(mix, 0, -20.0F);
    rig.controller.setParameter(mix, 1, 80.0F);
    const auto changed = panOf();
    rig.controller.selectScene(0);

    CHECK(changed == std::vector{-20.0F, 80.0F});
    CHECK(panOf() == before);
}

TEST_CASE("What the DAW moves is the same in all scenes", "[model][scenes][automation]") {
    Rig rig;
    rig.controller.selectScene(1);
    rig.controller.setParameter(rig.unit, knob, 3.0F);
    const auto before = rig.controller.snapshot();

    const int slot = rig.controller.assignAutomation(rig.unit, knob).value();
    rig.controller.selectScene(0);
    CHECK(rig.level() == 3.0F);
    rig.player.setAutomation(slot, 1.0F);
    rig.controller.selectScene(1);
    CHECK(rig.level() == 12.0F);
    rig.controller.setParameter(rig.unit, knob, -5.0F);
    rig.controller.selectScene(0);
    CHECK(rig.level() == -5.0F);

    rig.controller.restoreSnapshot(before); // Undo also brings back the scenes.
    CHECK(rig.level() == 3.0F);
    rig.controller.selectScene(0);
    CHECK(rig.level() == -10.0F);
}

TEST_CASE("The DAW selects scenes in use on the audio thread", "[model][scenes][realtime]") {
    Rig rig;
    rig.controller.selectScene(1);
    rig.controller.setParameter(rig.unit, knob, 3.0F);
    TestAudio audio{2, blockSize, 0.1F};
    int allocations = 0;
    {
        const AllocationGuard guard;
        rig.player.setScene(0);
        rig.player.process(audio.block());
        allocations = guard.allocationCount();
    }
    CHECK(allocations == 0);
    CHECK(rig.level() == -10.0F);

    rig.player.setScene(5); // Empty.
    CHECK(rig.controller.scenes().selected == 0);
    CHECK_FALSE(rig.controller.scenes().isUsed(5));
    rig.controller.selectScene(1);
    rig.player.setScene(5); // No change, so the user keeps the scene.
    CHECK(rig.controller.scenes().selected == 1);
}

TEST_CASE("Undo returns to the scene of the edit", "[model][scenes][history]") {
    Rig rig;
    rig.controller.selectScene(1);
    RigHistory history;
    history.reset(rig.controller.snapshot());
    rig.controller.setParameter(rig.unit, knob, 3.0F);
    history.record(rig.controller.snapshot());
    rig.controller.selectScene(0);
    history.followScene(0);

    rig.controller.restoreSnapshot(history.undo().value());
    CHECK(rig.controller.scenes().selected == 1);
    CHECK(rig.level() == -10.0F);
    CHECK_FALSE(history.canUndo()); // Switching was not an edit.

    rig.controller.restoreSnapshot(history.redo().value());
    CHECK(rig.controller.scenes().selected == 1);
    CHECK(rig.level() == 3.0F);
}

TEST_CASE("Undo empties a scene that was just started", "[model][scenes][history]") {
    Rig rig;
    RigHistory history;
    history.reset(rig.controller.snapshot());
    rig.controller.selectScene(4);
    history.record(rig.controller.snapshot());

    rig.controller.restoreSnapshot(history.undo().value());

    CHECK(rig.controller.scenes() == SceneList{});
    rig.controller.restoreSnapshot(history.redo().value());
    CHECK(rig.controller.scenes().selected == 4);
}

TEST_CASE("Scenes are saved with rigs and presets", "[model][scenes]") {
    Rig rig;
    rig.controller.renameScene(0, "Zwrotka");
    rig.controller.selectScene(7);
    rig.controller.renameScene(7, "Solówka");
    rig.controller.setParameter(rig.unit, knob, 3.0F);
    const auto units = rig.controller.state();

    const auto savedRig = rigStateFromJson(toJson(RigState{.units = units}));
    const auto savedPreset =
        presetFromJson(toJson(Preset{.name = "x", .tags = {}, .units = units}));

    REQUIRE(savedRig.has_value());
    CHECK(savedRig->units == units);
    REQUIRE(savedPreset.has_value());
    CHECK(savedPreset->units == units);
    Rig other;
    other.controller.restore(savedRig->units);
    CHECK(other.controller.state() == units);
    CHECK(other.level() == 3.0F);
    other.controller.selectScene(0);
    CHECK(other.level() == -10.0F);
}

// Written by the first version with scenes. It must load forever.
TEST_CASE("The first format with scenes still loads", "[model][scenes][compatibility]") {
    const auto state = rigStateFromJson(R"({
        "formatVersion": 3, "inputLevelDb": 0, "outputLevelDb": 0,
        "scenes": {"1": {"name": "Clean"}, "3": {"name": ""}}, "selectedScene": 3,
        "splits": [],
        "units": [{"id": "utility.level", "bypassed": false, "parameters": {"level": -1},
                   "laterScenes": {"3": {"bypassed": true, "parameters": {"level": 2}}}}]
    })");

    REQUIRE(state.has_value());
    Rig rig;
    rig.controller.restore(state->units);
    CHECK(rig.controller.scenes().names[0] == "Clean");
    CHECK(rig.controller.scenes().selected == 2);
    CHECK(rig.level() == 2.0F);
    CHECK(rig.isOff());
    rig.controller.selectScene(0);
    CHECK(rig.level() == -1.0F);
    CHECK_FALSE(rig.isOff());
}

// Written by the version on the main branch before splits and scenes.
TEST_CASE("Older rigs and presets have one scene", "[model][scenes][compatibility]") {
    const auto rig = rigStateFromJson(R"({
        "formatVersion": 2, "inputLevelDb": 0, "outputLevelDb": 0,
        "units": [{"id": "utility.level", "bypassed": true, "parameters": {"level": -6}}]
    })");
    const auto preset = presetFromJson(R"({
        "formatVersion": 1, "name": "Old", "tags": [],
        "units": [{"id": "utility.level", "bypassed": false, "parameters": {"level": 1.5}}]
    })");

    REQUIRE(rig.has_value());
    CHECK(rig->units.scenes == SceneList{});
    CHECK(rig->units.start.front().laterScenes.empty());
    REQUIRE(preset.has_value());
    CHECK(preset->units.scenes == SceneList{});
}

TEST_CASE("Damaged scenes are left out", "[model][scenes]") {
    const auto state = rigStateFromJson(R"({
        "formatVersion": 3, "selectedScene": 5,
        "scenes": {"0": {}, "2": {"name": 7}, "3": 1, "9": {"name": "x"}, "x": {}},
        "units": [{"id": "utility.level", "parameters": {"level": -1},
                   "laterScenes": {"2": {"parameters": {"level": 1e30}}, "9": {}, "x": 3}}]
    })");
    REQUIRE(state.has_value());

    Rig rig;
    rig.controller.restore(state->units);

    SceneList expected;
    expected.names[1] = "";
    CHECK(rig.controller.scenes() == expected);
    rig.controller.selectScene(1);
    CHECK(rig.level() == 12.0F);
    CHECK_FALSE(rigStateFromJson(R"({"formatVersion": 3, "selectedScene": 1e99, "scenes": []})")
                    ->units.scenes.isUsed(1));
}

TEST_CASE("Scenes can't switch off the mix of a path", "[model][scenes][split]") {
    Rig rig;
    rig.controller.addSplit(rig.unit);
    rig.controller.selectScene(1);
    auto units = rig.controller.state();
    units.splits[0].paths[0].mix.laterScenes.at(1).isBypassed = true;

    rig.controller.restore(units);

    CHECK_FALSE(rig.controller.layout().splits[0].paths[0].mix.isBypassed);
}

TEST_CASE("Switching scenes doesn't click", "[model][scenes][slow]") {
    RigPlayer player;
    RigController rig{player};
    rig.restore(defaultRig().units);
    rig.prepare({.sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2});
    rig.selectScene(1);
    const bool switchesUnits = GENERATE(false, true);
    const float knobPosition = GENERATE(0.0F, 0.5F, 1.0F);
    CAPTURE(switchesUnits, knobPosition);
    for (const auto& unit : rig.units()) {
        const auto knobs = unit.description->parameters;
        for (std::size_t i = 0; i < knobs.size(); ++i) {
            const float value = std::lerp(knobs[i].minimum, knobs[i].maximum, knobPosition);
            rig.setParameter(unit.instanceId, static_cast<int>(i), value);
        }
        if (switchesUnits) {
            rig.setBypassed(unit.instanceId, !unit.isBypassed);
        }
    }
    NotePlayer note{player};
    static_cast<void>(note.largestBend(1500));
    const float bendInSecond = note.largestBend(300);
    player.setScene(0);
    static_cast<void>(note.largestBend(1500));
    const float steadyBend = std::max(bendInSecond, note.largestBend(300));

    float switchingBend = 0.0F;
    for (int i = 1; i <= 20; ++i) {
        player.setScene(i % 2);
        switchingBend = std::max(switchingBend, note.largestBend(37));
    }

    // A smooth fade of the loudest sounds bends a little more than the note itself.
    CAPTURE(steadyBend, switchingBend, note.loudest());
    CHECK(switchingBend < steadyBend + 0.01F * note.loudest());
}

TEST_CASE("Echoes and reverb ring out into the next scene", "[model][scenes]") {
    const auto* const id = GENERATE("delay.digital", "reverb.room");
    CAPTURE(id);
    RigPlayer player;
    RigController rig{player};
    const auto unit = rig.addUnit(id, 0).value();
    rig.prepare({.sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2});
    rig.selectScene(1);
    rig.setBypassed(unit, true);
    rig.setParameter(unit, 3, 0.0F); // The mix, which echoes from the first scene ignore.
    rig.selectScene(0);
    NotePlayer note{player};
    static_cast<void>(note.largestBend(200));

    player.setScene(1);
    float echoes = 0.0F;
    for (int i = 0; i < 300; ++i) { // 0.4 seconds of silence.
        TestAudio silence{2, blockSize};
        player.process(silence.block());
        echoes = i > 100 ? std::max(echoes, silence.peak()) : 0.0F;
    }

    CHECK(echoes > 0.003F);
}
