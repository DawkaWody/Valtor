#include "model/history/RigHistory.h"

#include <catch2/catch_test_macros.hpp>

using namespace valtor::model;

namespace {

RigSnapshot rigWithUnit(InstanceId id) {
    return {.units = {{.instanceId = id, .state = {.unitId = "x", .parameters = {}, .file = {}}}}};
}

} // namespace

TEST_CASE("RigHistory steps back and forward", "[model][history]") {
    RigHistory history;
    history.reset(rigWithUnit(1));
    history.record(rigWithUnit(2));
    history.record(rigWithUnit(3));

    CHECK(history.undo() == rigWithUnit(2));
    CHECK(history.undo() == rigWithUnit(1));
    CHECK_FALSE(history.undo().has_value());
    CHECK(history.redo() == rigWithUnit(2));
    CHECK(history.redo() == rigWithUnit(3));
    CHECK_FALSE(history.redo().has_value());
}

TEST_CASE("RigHistory forgets undone versions after a new edit", "[model][history]") {
    RigHistory history;
    history.reset(rigWithUnit(1));
    history.record(rigWithUnit(2));
    static_cast<void>(history.undo());

    history.record(rigWithUnit(3));

    CHECK_FALSE(history.canRedo());
    CHECK(history.undo() == rigWithUnit(1));
}

TEST_CASE("RigHistory ignores a rig that did not change", "[model][history]") {
    RigHistory history;
    history.reset(rigWithUnit(1));

    history.record(rigWithUnit(1));

    CHECK_FALSE(history.canUndo());
}

TEST_CASE("RigHistory keeps a limited number of versions", "[model][history]") {
    RigHistory history;
    history.reset(rigWithUnit(0));
    for (int i = 1; i <= 1000; ++i) {
        history.record(rigWithUnit(i));
    }

    std::size_t steps = 0;
    while (history.undo()) {
        ++steps;
    }

    CHECK(steps == RigHistory::maximumLength - 1);
}
