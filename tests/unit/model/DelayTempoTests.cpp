#include "model/history/RigHistory.h"
#include "model/rig/DelayTempo.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using namespace valtor::model;

namespace {

constexpr auto delayId = "delay.digital";

float delayTime(const RigController& rig, std::size_t unit) {
    return rig.units().at(unit).parameters.at(0);
}

} // namespace

TEST_CASE("Delays follow the tempo in three note lengths", "[model][rig]") {
    valtor::engine::RigPlayer player;
    RigController rig{player};
    rig.addUnit(delayId, 0);
    rig.addUnit("utility.level", 1);
    rig.addUnit(delayId, 2);

    CHECK(setDelaysToTempo(rig, 120.0, EchoLength::quarter) == 2);
    CHECK_THAT(delayTime(rig, 0), WithinAbs(500.0, 1e-3));
    CHECK_THAT(delayTime(rig, 2), WithinAbs(500.0, 1e-3));
    setDelaysToTempo(rig, 120.0, EchoLength::dottedEighth);
    CHECK_THAT(delayTime(rig, 0), WithinAbs(375.0, 1e-3));
    setDelaysToTempo(rig, 120.0, EchoLength::eighth);
    CHECK_THAT(delayTime(rig, 0), WithinAbs(250.0, 1e-3));
}

TEST_CASE("Delays that would be too long are halved", "[model][rig]") {
    valtor::engine::RigPlayer player;
    RigController rig{player};
    rig.addUnit(delayId, 0);

    setDelaysToTempo(rig, 30.0, EchoLength::quarter); // Two seconds.

    CHECK_THAT(delayTime(rig, 0), WithinAbs(1000.0, 1e-3));
}

TEST_CASE("Setting all delays to the tempo is one step for undo", "[model][rig]") {
    valtor::engine::RigPlayer player;
    RigController rig{player};
    rig.addUnit(delayId, 0);
    rig.addUnit(delayId, 1);
    RigHistory history;
    history.reset(rig.snapshot());

    setDelaysToTempo(rig, 120.0, EchoLength::quarter);
    history.record(rig.snapshot());
    rig.restoreSnapshot(history.undo().value());

    CHECK_THAT(delayTime(rig, 0), WithinAbs(380.0, 1e-3));
    CHECK_THAT(delayTime(rig, 1), WithinAbs(380.0, 1e-3));
    CHECK_FALSE(history.canUndo());
}

TEST_CASE("A rig without delays ignores the tempo", "[model][rig]") {
    valtor::engine::RigPlayer player;
    RigController rig{player};
    rig.addUnit("utility.level", 0);

    CHECK(setDelaysToTempo(rig, 120.0, EchoLength::quarter) == 0);
}
