#include "model/library/Preset.h"
#include "model/rig/RigController.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::noAutomationSlot;
using valtor::engine::Place;
using valtor::engine::RigPlayer;
using valtor::tests::TestAudio;
using namespace valtor::model;

namespace {

constexpr auto levelId = "utility.level";
constexpr int blockSize = 64;

/// A unit before the split, one on the first path, none on the second and one after.
struct SplitRig {
    RigPlayer player;
    RigController rig{player};
    InstanceId before = rig.addUnit(levelId, 0).value();
    InstanceId middle = rig.addUnit(levelId, 1).value();
    InstanceId after = rig.addUnit(levelId, 2).value();
    InstanceId secondMix = rig.addSplit(middle).value();
    InstanceId firstMix = rig.layout().splits[0].paths[0].mix.instanceId;

    SplitRig() {
        rig.prepare({.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 2});
    }

    /// The units in playing order, including the mixes.
    [[nodiscard]] std::vector<InstanceId> order() const {
        std::vector<InstanceId> ids;
        for (const auto& unit : rig.units()) {
            ids.push_back(unit.instanceId);
        }
        return ids;
    }

    /// The lowest level while constant sound plays, after which any fade is over.
    float lowestLevel() {
        float lowest = 100.0F;
        for (int i = 0; i < 30; ++i) {
            TestAudio audio{2, blockSize, 1.0F};
            player.process(audio.block());
            lowest = std::min(lowest, *std::ranges::min_element(audio.channel(0)));
        }
        return lowest;
    }
};

// Written by the first version with splits. It must load forever.
constexpr auto splitUnits = R"(
    "units": [{"id": "utility.level", "bypassed": false, "parameters": {"level": -1}}],
    "splits": [{
        "paths": [
            {"units": [{"id": "utility.level", "bypassed": true, "parameters": {"level": -2}}],
             "mix": {"id": "split.pathA", "bypassed": false,
                     "parameters": {"level": -3, "pan": -50}, "automation": {"pan": 7}}},
            {"units": [],
             "mix": {"id": "split.pathB", "bypassed": false,
                     "parameters": {"level": 2, "pan": 100}}}
        ],
        "after": [{"id": "utility.level", "bypassed": false, "parameters": {"level": -4}}]
    }])";

void checkSplitUnits(const RigUnits& units) {
    REQUIRE(units.start.size() == 1);
    CHECK(units.start[0].parameters.at("level") == -1.0F);
    REQUIRE(units.splits.size() == 1);
    const auto& [paths, after] = units.splits[0];
    REQUIRE(paths[0].units.size() == 1);
    CHECK(paths[0].units[0].isBypassed);
    CHECK(paths[0].mix.parameters.at("pan") == -50.0F);
    CHECK(paths[0].mix.automation.at("pan") == 7);
    CHECK(paths[1].units.empty());
    CHECK(paths[1].mix.parameters.at("level") == 2.0F);
    REQUIRE(after.size() == 1);
    CHECK(after[0].parameters.at("level") == -4.0F);
}

} // namespace

TEST_CASE("A split takes a unit onto its first path", "[model][split]") {
    const SplitRig f;

    CHECK(f.order() == std::vector{f.before, f.middle, f.firstMix, f.secondMix, f.after});
}

TEST_CASE("Splits can't be nested", "[model][split]") {
    SplitRig f;

    CHECK_FALSE(f.rig.addSplit(f.middle).has_value());
    CHECK_FALSE(f.rig.addSplit(f.firstMix).has_value());
    CHECK(f.rig.layout().splits.size() == 1);
}

TEST_CASE("A second split can come before or after the first", "[model][split]") {
    SplitRig f;

    REQUIRE(f.rig.addSplit(f.before).has_value());
    REQUIRE(f.rig.addSplit(std::nullopt).has_value());

    const auto layout = f.rig.layout();
    REQUIRE(layout.splits.size() == 3);
    CHECK(layout.start.empty());
    CHECK(layout.splits[0].paths[0].units[0].instanceId == f.before);
    CHECK(layout.splits[1].paths[0].units[0].instanceId == f.middle);
    CHECK(layout.splits[1].after[0].instanceId == f.after);
}

TEST_CASE("Units move into, between and out of paths", "[model][split]") {
    SplitRig f;

    f.rig.moveUnit(f.before, {0, 0, 1});
    CHECK(f.order() == std::vector{f.middle, f.firstMix, f.before, f.secondMix, f.after});
    f.rig.moveUnit(f.before, {1, 0, 0});
    CHECK(f.order() == std::vector{f.middle, f.before, f.firstMix, f.secondMix, f.after});
    f.rig.moveUnit(f.before, {99, 1});
    CHECK(f.order() == std::vector{f.middle, f.firstMix, f.secondMix, f.after, f.before});
}

TEST_CASE("The mix of a path stays where it is and always on", "[model][split]") {
    SplitRig f;
    const auto order = f.order();

    f.rig.moveUnit(f.firstMix, 0);
    f.rig.setBypassed(f.firstMix, true);

    CHECK(f.order() == order);
    CHECK_FALSE(f.rig.units()[2].isBypassed);
    CHECK_FALSE(f.rig.assignAutomation(f.firstMix, 2).has_value()); // Has only two knobs.
}

TEST_CASE("Places that don't exist are ignored", "[model][split]") {
    SplitRig f;
    const auto order = f.order();

    f.rig.moveUnit(f.before, {0, 5});
    CHECK_FALSE(f.rig.addUnit(levelId, {0, 1, 0}).has_value());

    CHECK(f.order() == order);
}

TEST_CASE("Removing a path keeps the units of the other one", "[model][split]") {
    SplitRig f;
    const auto added = f.rig.addUnit(levelId, {0, 0, 1}).value();

    SECTION("the second path") {
        f.rig.removeUnit(f.secondMix);
        CHECK(f.order() == std::vector{f.before, f.middle, f.after});
    }
    SECTION("the first path") {
        f.rig.removeUnit(f.firstMix);
        CHECK(f.order() == std::vector{f.before, added, f.after});
    }
    CHECK(f.rig.layout().splits.empty());
}

TEST_CASE("A new split doesn't change the level", "[model][split]") {
    SplitRig f;

    CHECK_THAT(f.lowestLevel(), WithinAbs(1.0, 0.01));
}

TEST_CASE("Level and pan of a path are heard", "[model][split]") {
    SplitRig f;
    f.rig.setParameter(f.firstMix, 0, -60.0F);
    f.rig.setParameter(f.secondMix, 0, 0.0F);
    f.rig.setParameter(f.secondMix, 1, 100.0F);
    f.lowestLevel();

    TestAudio audio{2, blockSize, 1.0F};
    f.player.process(audio.block());

    CHECK_THAT(audio.channel(0).back(), WithinAbs(0.0, 0.01));
    CHECK_THAT(audio.channel(1).back(), WithinAbs(1.414, 0.01));
    CHECK(f.rig.takePeak(f.secondMix) > 1.0F);
}

TEST_CASE("Undo restores a removed path with its settings", "[model][split]") {
    SplitRig f;
    f.rig.setParameter(f.secondMix, 1, 30.0F);
    f.rig.assignAutomation(f.secondMix, 1);
    const auto before = f.rig.snapshot();
    f.rig.removeUnit(f.secondMix);

    f.rig.restoreSnapshot(before);

    CHECK(f.rig.snapshot() == before);
}

TEST_CASE("Undoing the level of a path does not interrupt the sound", "[model][split]") {
    SplitRig f;
    const auto before = f.rig.snapshot();
    f.rig.setParameter(f.secondMix, 0, 0.0F);

    f.rig.restoreSnapshot(before);

    CHECK(f.lowestLevel() > 0.99F);
}

TEST_CASE("Undoing a move onto a path is noticed", "[model][split]") {
    SplitRig f;
    f.rig.removeUnit(f.middle);
    f.rig.removeUnit(f.after);
    const auto before = f.rig.snapshot();
    f.rig.moveUnit(f.before, {0, 0, 0}); // The playing order stays the same.

    f.rig.restoreSnapshot(before);

    CHECK(f.rig.snapshot() == before);
    CHECK(f.lowestLevel() < 0.1F); // The fade shows that the audio thread switched.
}

TEST_CASE("Automation moves the level of a path", "[model][split]") {
    SplitRig f;
    const auto slot = f.rig.assignAutomation(f.secondMix, 0).value();

    f.player.setAutomation(slot, 1.0F);

    CHECK(f.rig.units()[3].parameters[0] == 12.0F);
}

TEST_CASE("A rig with a split is the same after saving and loading", "[model][split]") {
    SplitRig f;
    f.rig.setParameter(f.firstMix, 1, -80.0F);
    f.rig.assignAutomation(f.firstMix, 1);
    const RigState saved{.units = f.rig.state()};

    const auto loaded = rigStateFromJson(toJson(saved));
    REQUIRE(loaded == saved);
    RigPlayer player;
    RigController other{player};
    other.restore(loaded->units);

    CHECK(other.state() == saved.units);
}

TEST_CASE("RigState loads files in format version 3", "[model][split][compatibility]") {
    const auto state = rigStateFromJson(std::string{R"({"formatVersion": 3,)"} + splitUnits + "}");

    REQUIRE(state.has_value());
    checkSplitUnits(state->units);
}

TEST_CASE("Presets load files in format version 2", "[model][split][compatibility]") {
    const auto preset =
        presetFromJson(std::string{R"({"formatVersion": 2, "name": "Wide",)"} + splitUnits + "}");

    REQUIRE(preset.has_value());
    checkSplitUnits(preset->units);
}

TEST_CASE("Damaged splits are repaired", "[model][split]") {
    const auto state = rigStateFromJson(R"({
        "formatVersion": 3, "units": 5,
        "splits": [
            3,
            {"paths": "none", "after": {}},
            {"paths": [
                7,
                {"units": [{"id": "from.theFuture"}, {"id": "utility.level"}],
                 "mix": {"id": "utility.level", "bypassed": true,
                         "parameters": {"level": 999, "pan": -1e30},
                         "automation": {"$on": 1, "level": 5000}}},
                {"units": [{"id": "utility.level"}]}
            ]}
        ]
    })");
    REQUIRE(state.has_value());
    RigPlayer player;
    RigController rig{player};

    rig.restore(state->units);

    const auto layout = rig.layout();
    REQUIRE(layout.splits.size() == 2);
    CHECK(layout.splits[0].paths[1].mix.parameters == std::vector{-6.0F, 0.0F});
    const auto& path = layout.splits[1].paths[1];
    CHECK(path.units.size() == 1);
    CHECK(path.mix.description->id == "split.pathB");
    CHECK_FALSE(path.mix.isBypassed);
    CHECK(path.mix.parameters == std::vector{12.0F, -100.0F});
    CHECK(path.mix.automationSlots == std::vector(3, noAutomationSlot));
}
