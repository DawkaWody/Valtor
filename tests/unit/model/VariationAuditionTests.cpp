#include "engine/core/RigPlayer.h"
#include "model/rig/DefaultRig.h"
#include "model/variations/VariationAudition.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace valtor::model;
using valtor::engine::RigPlayer;

namespace {

constexpr int treble = 3;

struct AuditionFixture {
    AuditionFixture() { rig.restore(defaultRig().units); }

    [[nodiscard]] UnitInfo amp() const {
        const auto units = rig.units();
        return *std::ranges::find_if(units, [](const UnitInfo& unit) {
            return unit.description->id == "amp.sparklingClean";
        });
    }

    [[nodiscard]] float trebleValue() const { return amp().parameters[treble]; }

    /// Moves the treble of the amp, which starts at 5, and switches the amp off.
    [[nodiscard]] Variation variation(float newTreble) const {
        const auto unit = amp();
        const auto knobs = unit.description->parameters;
        return {
            .scene = rig.scenes().selected,
            .changes = {
                {.unit = unit.instanceId,
                 .control = treble,
                 .knob = &knobs[treble],
                 .before = unit.parameters[treble],
                 .after = newTreble},
                {.unit = unit.instanceId,
                 .control = static_cast<int>(knobs.size()),
                 .before = 1.0F,
                 .after = 0.0F},
            },
        };
    }

    RigPlayer player;
    RigController rig{player};
    VariationAudition audition{rig};
};

} // namespace

TEST_CASE("Listening to variations never loses the original", "[model][variations]") {
    AuditionFixture fixture;
    const auto before = fixture.rig.snapshot();
    const auto first = fixture.variation(7.0F);
    const auto second = fixture.variation(2.0F);

    fixture.audition.listenTo(first);
    CHECK(fixture.trebleValue() == 7.0F);
    CHECK(fixture.amp().isBypassed);
    fixture.audition.listenTo(second);
    CHECK(fixture.trebleValue() == 2.0F);
    CHECK(fixture.audition.original() == before);

    fixture.audition.stop();
    CHECK(fixture.rig.snapshot() == before);
    CHECK_FALSE(fixture.audition.scene().has_value());
}

TEST_CASE("A kept variation becomes the original", "[model][variations]") {
    AuditionFixture fixture;
    fixture.audition.listenTo(fixture.variation(7.0F));

    fixture.audition.keep();
    fixture.audition.stop();

    CHECK(fixture.trebleValue() == 7.0F);
    CHECK(fixture.audition.original() == fixture.rig.snapshot());
}

TEST_CASE("Edits made while listening stay when the original returns", "[model][variations]") {
    AuditionFixture fixture;
    const auto ampId = fixture.amp().instanceId;
    fixture.audition.listenTo(fixture.variation(7.0F));

    fixture.rig.setParameter(ampId, treble, 9.0F); // The user's own choice.
    fixture.rig.setParameter(ampId, 0, 1.0F);
    fixture.rig.removeUnit(fixture.rig.units().front().instanceId);
    fixture.audition.stop();

    CHECK(fixture.trebleValue() == 9.0F);
    CHECK(fixture.amp().parameters[0] == 1.0F);
    CHECK_FALSE(fixture.amp().isBypassed);
    CHECK(fixture.rig.units().size() == defaultRig().units.start.size() - 1);
}

TEST_CASE("The original returns in its scene when another one plays", "[model][variations]") {
    AuditionFixture fixture;
    fixture.rig.selectScene(2);
    const auto before = fixture.rig.snapshot();
    fixture.audition.listenTo(fixture.variation(7.0F));
    fixture.rig.selectScene(0); // As a DAW may do at any time.

    CHECK(fixture.trebleValue() == 5.0F);
    fixture.audition.stop();
    fixture.rig.selectScene(2);

    CHECK(fixture.rig.snapshot() == before);
}

TEST_CASE("A variation never moves what belongs to the DAW", "[model][variations]") {
    AuditionFixture fixture;
    fixture.rig.assignAutomation(fixture.amp().instanceId, treble);
    const auto before = fixture.rig.snapshot();

    fixture.audition.listenTo(fixture.variation(7.0F));

    CHECK(fixture.trebleValue() == 5.0F);
    CHECK(fixture.audition.original() == before);
}

TEST_CASE("A variation of a rig that was replaced changes nothing", "[model][variations]") {
    AuditionFixture fixture;
    fixture.audition.listenTo(fixture.variation(7.0F));

    fixture.rig.restore(defaultRig().units);
    const auto loaded = fixture.rig.snapshot();

    CHECK(fixture.audition.original() == loaded);
    fixture.audition.stop();
    CHECK(fixture.rig.snapshot() == loaded);
}
