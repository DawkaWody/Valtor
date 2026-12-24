#include "ui/chain/ChainStrip.h"

#include <catch2/catch_test_macros.hpp>

using valtor::engine::RigPlayer;
using valtor::model::InstanceId;
using valtor::model::RigController;
using valtor::ui::ChainStrip;

namespace {

constexpr auto levelId = "utility.level";

/// A strip that shows three units.
struct Fixture {
    RigPlayer player;
    RigController rig{player};
    InstanceId first = rig.addUnit(levelId, 0).value();
    InstanceId second = rig.addUnit(levelId, 1).value();
    InstanceId third = rig.addUnit(levelId, 2).value();
    ChainStrip strip{rig};

    void press(int keyCode, juce::ModifierKeys modifiers = {}) {
        strip.keyPressed(juce::KeyPress{keyCode, modifiers, 0});
    }

    [[nodiscard]] std::vector<InstanceId> order() const {
        std::vector<InstanceId> ids;
        for (const auto& unit : rig.units()) {
            ids.push_back(unit.instanceId);
        }
        return ids;
    }
};

} // namespace

TEST_CASE("ChainStrip selects units with the arrow keys", "[app][chain]") {
    Fixture f;
    REQUIRE(f.strip.selectedUnit() == f.first);

    f.press(juce::KeyPress::leftKey);
    CHECK(f.strip.selectedUnit() == f.first);
    f.press(juce::KeyPress::rightKey);
    CHECK(f.strip.selectedUnit() == f.second);
}

TEST_CASE("ChainStrip moves the selected unit with Ctrl and the arrow keys", "[app][chain]") {
    Fixture f;

    f.press(juce::KeyPress::rightKey, juce::ModifierKeys::commandModifier);

    CHECK(f.order() == std::vector{f.second, f.first, f.third});
    CHECK(f.strip.selectedUnit() == f.first);
}

TEST_CASE("ChainStrip switches the selected unit off with space", "[app][chain]") {
    Fixture f;
    int edits = 0;
    f.strip.onEdited = [&edits] { ++edits; };

    f.press(juce::KeyPress::spaceKey);

    CHECK(f.rig.units()[0].isBypassed);
    CHECK(edits == 1);
}

TEST_CASE("ChainStrip selects the neighbour of a removed unit", "[app][chain]") {
    Fixture f;
    f.press(juce::KeyPress::rightKey);

    f.press(juce::KeyPress::deleteKey);
    CHECK(f.order() == std::vector{f.first, f.third});
    CHECK(f.strip.selectedUnit() == f.third);

    f.press(juce::KeyPress::deleteKey);
    f.press(juce::KeyPress::deleteKey);
    CHECK(f.rig.units().empty());
    CHECK_FALSE(f.strip.selectedUnit().has_value());
}
