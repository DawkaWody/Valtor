#include "ui/chain/ChainStrip.h"

#include <catch2/catch_test_macros.hpp>

#include <stdexcept>

using valtor::engine::Place;
using valtor::engine::RigPlayer;
using valtor::model::InstanceId;
using valtor::model::RigController;
using valtor::ui::ChainStrip;
using valtor::ui::UnitTile;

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

    /// Splits around the middle unit. The mix of the second path is then selected.
    void split() {
        strip.setSize(900, 110);
        press(juce::KeyPress::rightKey);
        strip.addSplit();
    }

    [[nodiscard]] std::optional<Place> placeOf(InstanceId id) const {
        return rig.layout().placeOf([id](const auto& unit) { return unit.instanceId == id; });
    }

    [[nodiscard]] std::vector<InstanceId> order() const {
        std::vector<InstanceId> ids;
        for (const auto& unit : rig.units()) {
            ids.push_back(unit.instanceId);
        }
        return ids;
    }
};

UnitTile& tileOf(const juce::Component& parent, InstanceId id) {
    for (auto* child : parent.getChildren()) {
        if (auto* tile = dynamic_cast<UnitTile*>(child)) {
            if (tile->instanceId() == id) {
                return *tile;
            }
        }
    }
    throw std::runtime_error{"No such tile"};
}

/// The component inside the viewport that holds the tiles.
juce::Component& rowOf(const ChainStrip& strip) {
    for (auto* child : strip.getChildren()) {
        if (const auto* viewport = dynamic_cast<juce::Viewport*>(child)) {
            return *viewport->getViewedComponent();
        }
    }
    throw std::runtime_error{"No viewport"};
}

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

TEST_CASE("ChainStrip adds a split and puts the next unit on its empty path", "[app][chain]") {
    Fixture f;
    f.split();

    f.strip.addUnit(levelId);

    const auto added = f.strip.selectedUnit().value();
    CHECK(f.placeOf(f.second) == Place{0, 0, 0});
    CHECK(f.placeOf(added) == Place{0, 0, 1});
    CHECK(f.placeOf(f.third) == Place{0, 1});
}

TEST_CASE("ChainStrip selects across the paths of a split", "[app][chain]") {
    Fixture f;
    f.split();
    const auto secondMix = f.strip.selectedUnit().value();
    const auto firstMix = f.rig.layout().splits[0].paths[0].mix.instanceId;
    const auto selectWith = [&f](int key) {
        f.press(key);
        return f.strip.selectedUnit();
    };

    CHECK(selectWith(juce::KeyPress::upKey) == firstMix);
    CHECK(selectWith(juce::KeyPress::leftKey) == f.second);
    CHECK(selectWith(juce::KeyPress::downKey) == secondMix);
    CHECK(selectWith(juce::KeyPress::rightKey) == f.third);
    CHECK(selectWith(juce::KeyPress::downKey) == f.third);
    CHECK(selectWith(juce::KeyPress::leftKey) == firstMix);
}

TEST_CASE("ChainStrip moves a unit through a split with the keyboard", "[app][chain]") {
    Fixture f;
    f.split();
    f.press(juce::KeyPress::leftKey); // The empty path leads back to the first unit.
    REQUIRE(f.strip.selectedUnit() == f.first);
    const auto move = [&f](int key) {
        f.press(key, juce::ModifierKeys::commandModifier);
        return f.placeOf(f.first);
    };

    CHECK(move(juce::KeyPress::rightKey) == Place{0, 0, 0});
    CHECK(move(juce::KeyPress::rightKey) == Place{1, 0, 0});
    CHECK(move(juce::KeyPress::downKey) == Place{0, 0, 1});
    CHECK(move(juce::KeyPress::rightKey) == Place{0, 1});
    CHECK(move(juce::KeyPress::rightKey) == Place{1, 1});
    CHECK(move(juce::KeyPress::rightKey) == Place{1, 1});
    CHECK(move(juce::KeyPress::leftKey) == Place{0, 1});
    CHECK(move(juce::KeyPress::leftKey) == Place{1, 0, 0});
    CHECK(f.strip.selectedUnit() == f.first);
}

TEST_CASE("ChainStrip drops a unit onto a path and back", "[app][chain]") {
    Fixture f;
    f.split();
    const auto& row = rowOf(f.strip);
    const auto mix = tileOf(row, f.strip.selectedUnit().value()).getBounds();

    tileOf(row, f.third).onDropped({mix.getX() - 20, mix.getCentreY()});
    CHECK(f.placeOf(f.third) == Place{0, 0, 1});

    f.strip.refresh();
    tileOf(row, f.third).onDropped({1, 10});
    CHECK(f.order().front() == f.third);
}

TEST_CASE("ChainStrip removes a path with the delete key", "[app][chain]") {
    Fixture f;
    f.split();

    f.press(juce::KeyPress::deleteKey);

    CHECK(f.order() == std::vector{f.first, f.second, f.third});
}

TEST_CASE("ChainStrip shows every tile of a split without overlap", "[app][chain]") {
    Fixture f;
    f.split();
    f.strip.addUnit(levelId);
    f.strip.addUnit(levelId);
    const auto& row = rowOf(f.strip);

    const auto tiles = row.getChildren();
    REQUIRE(tiles.size() == 7);
    for (const auto* tile : tiles) {
        CHECK(row.getLocalBounds().contains(tile->getBounds()));
        for (const auto* other : tiles) {
            CHECK((tile == other || !tile->getBounds().intersects(other->getBounds())));
        }
    }
}
