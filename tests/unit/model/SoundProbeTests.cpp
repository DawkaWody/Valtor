#include "engine/core/RigPlayer.h"
#include "engine/units/UnitRegistry.h"
#include "model/variations/SoundProbe.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>
#include <string_view>

using namespace valtor::model;
using valtor::engine::ModulatorKind;

namespace {

void checkSame(const SoundPrint& sound, const SoundPrint& expected) {
    CHECK(sound.normalDb == expected.normalDb);
    CHECK(sound.peakDb == expected.peakDb);
    CHECK(sound.shape == expected.shape);
}

RigUnits rigOf(std::string_view unitId) {
    return {{.unitId = std::string{unitId}, .parameters = {}, .file = {}}};
}

} // namespace

TEST_CASE("SoundProbe hears the same rig the same way every time", "[model][variations][slow]") {
    for (const auto* description : valtor::engine::allUnitDescriptions()) {
        CAPTURE(description->id);
        valtor::engine::RigPlayer player;
        RigController rig{player};
        rig.restore(rigOf(description->id));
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
        checkSame(again, first);
    }
}

TEST_CASE("SoundProbe hears modulators the same way every time", "[model][variations][slow]") {
    valtor::engine::RigPlayer player;
    RigController rig{player};
    rig.restore(rigOf("amp.sparklingClean"));
    const auto amp = rig.units().front().instanceId;
    SoundProbe still{rig.snapshot(), 0.0F};
    const auto lfo = rig.addModulator(ModulatorKind::lfo);
    const auto envelope = rig.addModulator(ModulatorKind::envelopeFollower);
    REQUIRE(lfo.has_value());
    REQUIRE(envelope.has_value());
    REQUIRE(rig.setModulation(amp, 0, *lfo, 0.3F));
    REQUIRE(rig.setModulation(amp, 1, *envelope, -0.5F));
    SoundProbe probe{rig.snapshot(), 0.0F};
    const auto& knobs = rig.units().front().description->parameters;
    const ControlChange change{
        .unit = amp,
        .control = 1,
        .knob = &knobs[1],
        .before = knobs[1].defaultValue,
        .after = knobs[1].maximum,
    };

    const auto first = probe.listenWith({});
    const auto changed = probe.listenWith({change});
    const auto again = probe.listenWith({});

    CHECK(first.shape != still.listenWith({}).shape);
    CHECK(changed.shape != first.shape);
    checkSame(again, first);
}

TEST_CASE("SoundProbe hears a new part from the first note", "[model][variations][slow]") {
    for (const auto* description : valtor::engine::allUnitDescriptions()) {
        const auto knobs = description->parameters;
        valtor::engine::RigPlayer player;
        RigController rig{player};
        rig.restore(rigOf(description->id));
        const auto id = rig.units().front().instanceId;
        SoundProbe probe{rig.snapshot(), 0.0F};
        static_cast<void>(probe.listenWith({})); // So that there is a sound to fade from.

        for (std::size_t i = 0; i < knobs.size(); ++i) {
            if (knobs[i].group != valtor::engine::ParameterGroup::components) {
                continue;
            }
            CAPTURE(description->id, knobs[i].id);
            const ControlChange change{
                .unit = id,
                .control = static_cast<int>(i),
                .knob = &knobs[i],
                .before = knobs[i].defaultValue,
                .after =
                    knobs[i].defaultValue == knobs[i].maximum ? knobs[i].minimum : knobs[i].maximum,
            };
            rig.setParameter(id, change.control, change.after);
            SoundProbe builtWithIt{rig.snapshot(), 0.0F};
            rig.setParameter(id, change.control, change.before);

            checkSame(probe.listenWith({change}), builtWithIt.listenWith({}));
        }
    }
}

TEST_CASE("SoundProbe plays at the level that reaches the rig", "[model][variations][slow]") {
    SoundProbe normal{{}, 0.0F};
    SoundProbe louder{{}, 6.0F};

    const double difference = louder.listenWith({}).normalDb - normal.listenWith({}).normalDb;

    CHECK(difference > 5.9);
    CHECK(difference < 6.1);
}
