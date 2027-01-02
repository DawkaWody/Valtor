#include "engine/core/RigPlayer.h"
#include "engine/units/UnitRegistry.h"
#include "model/variations/SoundProbe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace valtor::model;

TEST_CASE("SoundProbe hears the same rig the same way every time", "[model][variations][slow]") {
    for (const auto* description : valtor::engine::allUnitDescriptions()) {
        CAPTURE(description->id);
        valtor::engine::RigPlayer player;
        RigController rig{player};
        rig.restore({{.unitId = std::string{description->id}, .parameters = {}, .file = {}}});
        SoundProbe probe{rig.snapshot(), 0.0F};
        const auto& knob = description->parameters.front();
        const ControlChange change{
            .unit = rig.units().front().instanceId,
            .control = 0,
            .knob = &knob,
            .before = knob.defaultValue,
            .after = knob.defaultValue == knob.maximum ? knob.minimum : knob.maximum,
        };

        const auto first = probe.listenWith({});
        const auto changed = probe.listenWith({change});
        const auto again = probe.listenWith({});

        CHECK(changed.isFinite);
        CHECK(again.normalDb == first.normalDb);
        CHECK(again.peakDb == first.peakDb);
        CHECK(again.shape == first.shape);
    }
}

TEST_CASE("SoundProbe plays at the level that reaches the rig", "[model][variations][slow]") {
    SoundProbe normal{{}, 0.0F};
    SoundProbe louder{{}, 6.0F};

    const double difference = louder.listenWith({}).normalDb - normal.listenWith({}).normalDb;

    CHECK(difference > 5.9);
    CHECK(difference < 6.1);
}
