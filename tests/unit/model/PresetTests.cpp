#include "model/library/BuiltInPresets.h"
#include "model/library/Preset.h"
#include "model/rig/RigController.h"

#include <catch2/catch_test_macros.hpp>

#include <set>

using valtor::engine::RigPlayer;
using namespace valtor::model;

TEST_CASE("A preset is the same after saving and reading", "[model][preset]") {
    const Preset preset{
        .name = "Żółty \"blues\"",
        .tags = {"warm", "blues"},
        .units = {{
            .unitId = "utility.level",
            .isBypassed = true,
            .parameters = {{"level", -3.0F}},
            .file = "/a/b.wav",
        }},
    };

    CHECK(presetFromJson(toJson(preset)) == preset);
}

TEST_CASE("The first preset format still loads", "[model][preset][compatibility]") {
    const auto preset = presetFromJson(R"({
        "formatVersion": 1, "name": "Old", "tags": ["warm"],
        "units": [{"id": "utility.level", "bypassed": false, "parameters": {"level": 1.5}}]
    })");

    REQUIRE(preset.has_value());
    CHECK(preset->name == "Old");
    CHECK(preset->tags == std::vector<std::string>{"warm"});
    REQUIRE(preset->units.start.size() == 1);
    CHECK(preset->units.start.front().parameters.at("level") == 1.5F);
}

TEST_CASE("Damaged and newer presets are rejected", "[model][preset]") {
    CHECK_FALSE(presetFromJson("").has_value());
    CHECK_FALSE(presetFromJson("[1, 2]").has_value());
    CHECK_FALSE(presetFromJson(R"({"formatVersion": 1, "units": []})").has_value());
    CHECK_FALSE(presetFromJson(R"({"formatVersion": 1, "name": "x"})").has_value());
    CHECK_FALSE(presetFromJson(R"({"formatVersion": 99, "name": "x", "units": []})").has_value());
}

TEST_CASE("Built-in presets use only units and knobs that exist", "[model][preset]") {
    std::set<std::string> names;
    for (const auto& preset : builtInPresets()) {
        CAPTURE(preset.name);
        RigPlayer player;
        RigController rig{player};
        rig.restore(preset.units);
        const auto expected = preset.units.start;
        const auto loaded = rig.state().start;

        CHECK(names.insert(preset.name).second);
        CHECK_FALSE(preset.tags.empty());
        REQUIRE(loaded.size() == expected.size());
        for (std::size_t i = 0; i < loaded.size(); ++i) {
            for (const auto& [id, value] : expected[i].parameters) {
                CAPTURE(id);
                REQUIRE(loaded[i].parameters.contains(id));
                CHECK(loaded[i].parameters.at(id) == value);
            }
        }
    }
}
