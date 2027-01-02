#include "model/library/Preset.h"
#include "model/rig/RigController.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>

using valtor::engine::LfoSetting;
using valtor::engine::ModulatorKind;
using valtor::engine::RigPlayer;
using valtor::engine::SequencerSetting;
using namespace valtor::model;

namespace {

/// A file as this version writes it, except for its first line. The mix of a path
/// and a unit after the split are moved too.
constexpr auto modulatedUnits = R"(
    "units": [
        {"id": "utility.level", "bypassed": false, "parameters": {"level": -6.0},
         "modulation": {"level": {"1": 0.5, "3": -0.25}}}
    ],
    "splits": [{
        "paths": [
            {"units": [], "mix": {"id": "split.pathA", "bypassed": false,
             "parameters": {"level": -6.0, "pan": 0.0}, "modulation": {"pan": {"3": 1.0}}}},
            {"units": [], "mix": {"id": "split.pathB", "bypassed": false,
             "parameters": {"level": -6.0, "pan": 0.0}}}
        ],
        "after": [
            {"id": "utility.level", "bypassed": false, "parameters": {"level": 0.0},
             "modulation": {"level": {"1": -1.0}}}
        ]
    }],
    "scenes": {"1": {"name": ""}}, "selectedScene": 1,
    "modulators": {
        "1": {"type": "lfo", "parameters":
              {"shape": 4.0, "sync": 1.0, "rate": 2.5, "length": 10.0, "phase": 90.0}},
        "3": {"type": "stepSequencer", "parameters": {"steps": 2.0, "level1": -75.0}}
    })";

void checkModulators(const RigUnits& units) {
    RigPlayer player;
    RigController rig{player};
    rig.restore(units);

    const auto modulators = rig.modulators();
    REQUIRE(modulators.size() == 2);
    CHECK(modulators[0].number == 0);
    CHECK(modulators[0].kind == ModulatorKind::lfo);
    CHECK(modulators[0].parameters == std::vector{4.0F, 1.0F, 2.5F, 10.0F, 90.0F});
    CHECK(modulators[1].number == 2);
    CHECK(modulators[1].kind == ModulatorKind::stepSequencer);
    CHECK(modulators[1].parameters[SequencerSetting::steps] == 2.0F);
    CHECK(modulators[1].parameters[SequencerSetting::firstLevel] == -75.0F);

    const auto layout = rig.layout();
    CHECK(layout.start[0].modulation[0].amounts[0] == 0.5F);
    CHECK(layout.start[0].modulation[0].amounts[2] == -0.25F);
    CHECK(layout.splits[0].paths[0].mix.modulation[1].amounts[2] == 1.0F);
    CHECK_FALSE(layout.splits[0].paths[1].mix.modulation[1].isModulated());
    CHECK(layout.splits[0].after[0].modulation[0].amounts[0] == -1.0F);
}

} // namespace

TEST_CASE("RigState loads files in format version 4", "[model][modulators][compatibility]") {
    const auto state =
        rigStateFromJson(std::string{R"({"formatVersion": 4,)"} + modulatedUnits + "}");

    REQUIRE(state.has_value());
    checkModulators(state->units);
}

TEST_CASE("Presets load files in format version 3", "[model][modulators][compatibility]") {
    const auto preset = presetFromJson(
        std::string{R"({"formatVersion": 3, "name": "Wobble",)"} + modulatedUnits + "}"
    );

    REQUIRE(preset.has_value());
    checkModulators(preset->units);
}

TEST_CASE("Older rigs and presets have no modulators", "[model][modulators][compatibility]") {
    const auto rig = rigStateFromJson(R"({
        "formatVersion": 3, "units": [{"id": "utility.level", "parameters": {"level": -6}}],
        "scenes": {"1": {"name": "Verse"}}, "selectedScene": 1
    })");
    const auto preset = presetFromJson(R"({
        "formatVersion": 2, "name": "Old", "units": [{"id": "utility.level"}]
    })");

    REQUIRE(rig.has_value());
    REQUIRE(preset.has_value());
    CHECK(rig->units.modulators == ModulatorList{});
    CHECK(rig->units.start[0].modulation.empty());
    CHECK(rig->units.start[0].parameters.at("level") == -6.0F);
    CHECK(preset->units.modulators == ModulatorList{});
}

TEST_CASE("Modulators are the same after saving and loading", "[model][modulators]") {
    RigPlayer player;
    RigController rig{player};
    rig.restore({{.unitId = "utility.level", .parameters = {}, .file = {}}});
    const auto unit = rig.units().front().instanceId;
    rig.addModulator(ModulatorKind::envelopeFollower);
    const auto lfo = rig.addModulator(ModulatorKind::lfo).value();
    rig.setModulatorParameter(lfo, LfoSetting::rate, 0.3F);
    rig.setModulation(unit, 0, lfo, -0.1F);
    const RigState state{.units = rig.state()};
    const Preset preset{.name = "Wobble", .tags = {}, .units = rig.state()};

    CHECK(rigStateFromJson(toJson(state)) == state);
    CHECK(presetFromJson(toJson(preset)) == preset);
}

TEST_CASE("Damaged modulators are left out and the rest is kept", "[model][modulators]") {
    const auto state = rigStateFromJson(R"({
        "formatVersion": 4,
        "units": [
            {"id": "cabinet.openBack1x12", "modulation": {
                "microphone1On": {"1": 1.0}, "level": {"1": 99, "2": 1, "3": "x", "9": 1, "-1": 1},
                "fromTheFuture": {"1": 1}, "lowCut": 7, "highCut": [1]}},
            {"id": "utility.level", "modulation": "all"}
        ],
        "modulators": {
            "1": {"type": "lfo", "parameters": {"rate": -5, "shape": 1000, "phase": "x"}},
            "2": {"type": "fromTheFuture", "parameters": {}},
            "3": {"type": 3}, "4": 7, "5": {}, "0": {"type": "lfo"}, "9": {"type": "lfo"}
        }
    })");
    REQUIRE(state.has_value());
    RigPlayer player;
    RigController rig{player};

    rig.restore(state->units);

    const auto modulators = rig.modulators();
    REQUIRE(modulators.size() == 1);
    CHECK(modulators[0].parameters == std::vector{5.0F, 0.0F, 0.02F, 7.0F, 0.0F});
    const auto cabinet = rig.state().start.at(0);
    REQUIRE(cabinet.modulation.size() == 1);
    CHECK(cabinet.modulation.at("level") == std::map<int, float>{{0, 1.0F}});
    CHECK(rig.state().start.at(1).modulation.empty());
}

TEST_CASE("A list of modulators of the wrong type is ignored", "[model][modulators]") {
    const auto* modulators = GENERATE("7", "[]", "null", "\"lfo\"");
    CAPTURE(modulators);

    const auto state =
        rigStateFromJson(std::string{R"({"formatVersion": 4, "modulators": )"} + modulators + "}");

    REQUIRE(state.has_value());
    CHECK(state->units.modulators == ModulatorList{});
}

TEST_CASE("A file can't give a modulator more targets than it can have", "[model][modulators]") {
    RigUnits units;
    units.modulators[0] = ModulatorState{.kindId = "lfo", .parameters = {}};
    for (int i = 0; i < maximumModulatorTargets + 5; ++i) {
        units.start.push_back(
            {.unitId = "utility.level",
             .parameters = {},
             .file = {},
             .modulation = {{"level", {{0, 0.5F}}}}}
        );
    }
    RigPlayer player;
    RigController rig{player};

    rig.restore(units);

    int numTargets = 0;
    for (const auto& unit : rig.units()) {
        numTargets += unit.modulation[0].isModulated() ? 1 : 0;
    }
    CHECK(numTargets == maximumModulatorTargets);
}
