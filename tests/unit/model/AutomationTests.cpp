#include "model/rig/RigController.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>

using valtor::engine::noAutomationSlot;
using valtor::engine::numAutomationSlots;
using valtor::engine::RigPlayer;
using valtor::tests::AllocationGuard;
using valtor::tests::TestAudio;
using namespace valtor::model;

namespace {

constexpr auto levelId = "utility.level";
constexpr int knob = 0;
constexpr int onSwitch = 1;

struct Rig {
    RigPlayer player;
    RigController controller{player};
    InstanceId unit = controller.addUnit(levelId, 0).value();

    Rig() { controller.prepare({.sampleRate = 48000.0, .maximumBlockSize = 64, .numChannels = 1}); }
};

} // namespace

TEST_CASE("Automation moves an assigned knob and switch", "[model][automation]") {
    Rig rig;
    const auto knobSlot = rig.controller.assignAutomation(rig.unit, knob).value();
    const auto switchSlot = rig.controller.assignAutomation(rig.unit, onSwitch).value();
    REQUIRE(knobSlot != switchSlot);

    int allocations = 0;
    {
        const AllocationGuard guard;
        rig.player.setAutomation(knobSlot, 1.0F);
        rig.player.setAutomation(switchSlot, 0.0F);
        allocations = guard.allocationCount();
    }

    const auto unit = rig.controller.units().front();
    CHECK(unit.parameters.front() == 12.0F);
    CHECK(unit.isBypassed);
    CHECK(allocations == 0);
}

TEST_CASE("Automation that stays still leaves the knob to the user", "[model][automation]") {
    Rig rig;
    const auto slot = rig.controller.assignAutomation(rig.unit, knob).value();
    rig.player.setAutomation(slot, 1.0F);

    rig.controller.setParameter(rig.unit, knob, -10.0F);
    rig.player.setAutomation(slot, 1.0F);

    CHECK(rig.controller.units().front().parameters.front() == -10.0F);
}

TEST_CASE("Freed automation slots do nothing and are used again", "[model][automation]") {
    Rig rig;
    const auto slot = rig.controller.assignAutomation(rig.unit, knob).value();
    rig.controller.clearAutomation(rig.unit, knob);

    rig.player.setAutomation(slot, 1.0F);

    CHECK(rig.controller.units().front().parameters.front() == 0.0F);
    CHECK(rig.controller.assignAutomation(rig.unit, onSwitch) == slot);
}

TEST_CASE("Assigning fails when every automation slot is taken", "[model][automation]") {
    Rig rig;
    for (int i = 0; i < numAutomationSlots; ++i) {
        const auto id = rig.controller.addUnit(levelId, 0).value();
        REQUIRE(rig.controller.assignAutomation(id, knob) == i);
    }

    CHECK_FALSE(rig.controller.assignAutomation(rig.unit, knob).has_value());
}

TEST_CASE("Automation assignments are saved with the rig", "[model][automation]") {
    Rig rig;
    rig.controller.assignAutomation(rig.unit, onSwitch);
    rig.controller.assignAutomation(rig.unit, knob);
    const RigState saved{.units = rig.controller.state()};

    const auto loaded = rigStateFromJson(toJson(saved));
    REQUIRE(loaded == saved);
    Rig other;
    other.controller.restore(loaded->units);

    CHECK(other.controller.units().front().automationSlots == std::vector{1, 0});
}

TEST_CASE("Damaged automation assignments are ignored", "[model][automation]") {
    Rig rig;
    UnitState unit{.unitId = levelId, .parameters = {}, .file = {}};
    unit.automation = {{"level", 5000}, {UnitState::switchId, 3}, {"unknown", 4}};

    rig.controller.restore({unit, unit});

    const auto units = rig.controller.units();
    CHECK(units[0].automationSlots == std::vector{noAutomationSlot, 3});
    CHECK(units[1].automationSlots == std::vector{noAutomationSlot, noAutomationSlot});
}

TEST_CASE("Undo brings back an automation assignment", "[model][automation]") {
    Rig rig;
    const auto slot = rig.controller.assignAutomation(rig.unit, knob).value();
    const auto before = rig.controller.snapshot();
    rig.controller.clearAutomation(rig.unit, knob);

    rig.controller.restoreSnapshot(before);

    CHECK(rig.controller.units().front().automationSlots.front() == slot);
}
