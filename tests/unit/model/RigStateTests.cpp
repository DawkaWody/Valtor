#include "model/rig/RigState.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using namespace valtor::model;

TEST_CASE("RigState survives saving and loading", "[model][rig]") {
    const RigState original{
        .inputLevelDb = -3.5F,
        .outputLevelDb = 6.0F,
        .units = {
            {.unitId = "utility.level",
             .isBypassed = true,
             .parameters = {{"level", -6.0F}},
             .file = "/irs/žlutý.wav"},
            {.unitId = "utility.level", .isBypassed = false, .parameters = {}, .file = {}}
        },
    };

    CHECK(rigStateFromJson(toJson(original)) == original);
}

TEST_CASE("RigState still loads files in format version 1", "[model][rig][compatibility]") {
    const auto state =
        rigStateFromJson(R"({"formatVersion": 1, "inputLevelDb": -12, "outputLevelDb": 3})");

    CHECK(state == RigState{.inputLevelDb = -12.0F, .outputLevelDb = 3.0F, .units = {}});
}

TEST_CASE("RigState uses defaults for missing or mistyped values", "[model][rig]") {
    CHECK(rigStateFromJson(R"({"formatVersion": 1, "inputLevelDb": "loud"})") == RigState{});
}

TEST_CASE("RigState clamps values that are out of range", "[model][rig]") {
    const auto state =
        rigStateFromJson(R"({"formatVersion": 1, "inputLevelDb": 999, "outputLevelDb": -999})");

    CHECK(state == RigState{.inputLevelDb = 12.0F, .outputLevelDb = -60.0F, .units = {}});
}

TEST_CASE("RigState rejects unusable data", "[model][rig]") {
    const auto* text = GENERATE(
        "", "not json", "[]", "{}", R"({"formatVersion": 4})", R"({"formatVersion": "1"})"
    );
    CAPTURE(text);

    CHECK_FALSE(rigStateFromJson(text).has_value());
}

TEST_CASE("RigState still loads files in format version 2", "[model][rig][compatibility]") {
    const auto state = rigStateFromJson(R"({
        "formatVersion": 2, "inputLevelDb": 1, "outputLevelDb": 2,
        "units": [{"id": "utility.level", "bypassed": true, "parameters": {"level": -6}}]
    })");

    REQUIRE(state.has_value());
    REQUIRE(state->units.start.size() == 1);
    CHECK(state->units.start[0].unitId == "utility.level");
    CHECK(state->units.start[0].isBypassed);
    CHECK(state->units.start[0].parameters.at("level") == -6.0F);
}

TEST_CASE("RigState skips damaged units and keeps the rest", "[model][rig]") {
    const auto state = rigStateFromJson(R"({
        "formatVersion": 2,
        "units": [7, {"bypassed": true}, {"id": "utility.level", "parameters": {"level": "x"}}]
    })");

    REQUIRE(state.has_value());
    REQUIRE(state->units.start.size() == 1);
    CHECK(state->units.start[0].parameters.empty());
}
