#include "engine/core/ParameterPosition.h"
#include "engine/core/RigPlayer.h"
#include "engine/units/UnitRegistry.h"
#include "model/library/BuiltInPresets.h"
#include "model/rig/DefaultRig.h"
#include "model/variations/ControlRole.h"
#include "model/variations/VariationMaker.h"
#include "tests/support/RiffLoudness.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

using namespace valtor::model;
using valtor::engine::RigPlayer;

namespace {

/// A rig that can be varied and listened to.
struct Workshop {
    explicit Workshop(const RigUnits& units) { rig.restore(units); }

    /// Makes only two, because they take long in debug builds.
    [[nodiscard]] VariationSet
    make(const VariationLimits& limits = {}, std::uint64_t seed = 1) const {
        return makeVariations({.rig = rig.snapshot(), .limits = limits, .seed = seed, .count = 2});
    }

    [[nodiscard]] UnitInfo unit(InstanceId id) const {
        const auto units = rig.units();
        return *std::ranges::find(units, id, &UnitInfo::instanceId);
    }

    [[nodiscard]] InstanceId idOf(std::string_view unitId) const {
        const auto units = rig.units();
        return std::ranges::find_if(
                   units, [unitId](const UnitInfo& unit) { return unit.description->id == unitId; }
        )->instanceId;
    }

    [[nodiscard]] RigUnits with(const Variation& variation) const {
        auto changed = rig.snapshot();
        applyChanges(changed, variation.scene, variation.changes);
        return RigController::unitsOf(changed);
    }

    RigPlayer player;
    RigController rig{player};
};

RigUnits bluesRig() {
    return builtInPresets().back().units;
}

UnitState unit(std::string id) {
    return {.unitId = std::move(id), .parameters = {}, .file = {}};
}

std::vector<ControlChange> allChanges(const VariationSet& set) {
    std::vector<ControlChange> changes;
    for (const auto& variation : set.variations) {
        std::ranges::copy(variation.changes, std::back_inserter(changes));
    }
    return changes;
}

/// An amp or pedal with other settings than usual, before a cabinet.
RigUnits rigWith(std::string id, std::map<std::string, float, std::less<>> settings) {
    auto changed = unit(std::move(id));
    changed.parameters = std::move(settings);
    return {changed, unit("cabinet.openBack1x12")};
}

/// Whether a change only makes up for a difference in loudness.
bool isLevelChange(const ControlChange& change) {
    return change.knob != nullptr && isOutputLevel(*change.knob);
}

} // namespace

TEST_CASE(
    "The same seed gives the same variations and another seed others", "[model][variations][slow]"
) {
    const Workshop workshop{defaultRig().units};

    const auto first = workshop.make({}, 5);
    const auto again = workshop.make({}, 5);
    const auto other = workshop.make({}, 6);

    REQUIRE(first.variations.size() == 2);
    CHECK(first.problem == VariationProblem::none);
    CHECK(first.variations == again.variations);
    CHECK(first.variations != other.variations);
}

TEST_CASE(
    "Variations move a handful of knobs and none beyond the limit", "[model][variations][slow]"
) {
    const Workshop workshop{bluesRig()};
    constexpr float reach = 0.15F;

    const auto set = workshop.make({.reach = reach});

    REQUIRE_FALSE(set.variations.empty());
    for (const auto& variation : set.variations) {
        const auto numMoves = std::ranges::count_if(variation.changes, [](const auto& change) {
            return !isLevelChange(change);
        });
        CHECK(numMoves >= 1);
        CHECK(numMoves <= 5);
        CHECK(std::ranges::count_if(variation.changes, isLevelChange) <= 1);
    }
    for (const auto& change : allChanges(set)) {
        REQUIRE(change.knob != nullptr); // Switching wasn't allowed.
        CAPTURE(change.knob->id, change.before, change.after);
        CHECK(roleOf(*workshop.unit(change.unit).description, *change.knob) != ControlRole::onOff);
        if (change.knob->choices.empty() && !isLevelChange(change)) {
            const float distance = valtor::engine::positionOfValue(*change.knob, change.after) -
                                   valtor::engine::positionOfValue(*change.knob, change.before);
            CHECK(std::abs(distance) <= reach + 1e-4F);
        }
    }
}

TEST_CASE("Variations are about as loud as the original", "[model][variations][slow]") {
    const auto units = GENERATE(
        defaultRig().units,
        bluesRig(),
        rigWith("amp.custom", {{"preamp", 0.0F}}),
        rigWith("amp.custom", {{"preamp", 1.0F}}),
        rigWith("amp.custom", {{"preamp", 2.0F}}),
        rigWith("amp.modernHighGain", {{"preampTube", 2.0F}, {"powerTube", 3.0F}}),
        rigWith("drive.midPushOverdrive", {{"diodes", 1.0F}}),
        rigWith("drive.hardClipDistortion", {{"diodes", 2.0F}})
    );
    const Workshop workshop{units};
    const double original = valtor::tests::rigLoudnessDb(units); // With another riff.

    const auto set = makeVariations(
        {.rig = workshop.rig.snapshot(),
         .limits = {.reach = 0.5F, .maySwitch = true},
         .seed = 1,
         .count = 1}
    );

    REQUIRE_FALSE(set.variations.empty());
    for (const auto& variation : set.variations) {
        const double difference = valtor::tests::rigLoudnessDb(workshop.with(variation)) - original;
        CAPTURE(difference);
        CHECK(difference < 3.0);
        CHECK(difference > -6.0);
    }
}

TEST_CASE("Locked units and knobs of the DAW stay as they are", "[model][variations][slow]") {
    Workshop workshop{bluesRig()};
    const auto amp = workshop.idOf("amp.sparklingClean");
    const auto cabinet = workshop.idOf("cabinet.openBack1x12");
    const auto drive = workshop.idOf("drive.midPushOverdrive");
    workshop.rig.assignAutomation(drive, 0);
    workshop.rig.assignAutomation(drive, 3); // Its switch.

    const auto changes = allChanges(
        workshop.make({.reach = 0.3F, .maySwitch = true, .lockedUnits = {amp, cabinet}})
    );

    CHECK_FALSE(changes.empty());
    for (const auto& change : changes) {
        CHECK(change.unit != amp);
        CHECK(change.unit != cabinet);
        CHECK((change.unit != drive || (change.control != 0 && change.control != 3)));
    }
}

TEST_CASE(
    "Effects are switched only on request, but never amp or cabinet", "[model][variations][slow]"
) {
    const Workshop workshop{defaultRig().units};
    const auto isSwitch = [](const ControlChange& change) { return change.knob == nullptr; };

    const auto normal = allChanges(workshop.make());
    auto switched = allChanges(workshop.make({.maySwitch = true}));
    std::erase_if(switched, [&](const ControlChange& change) { return !isSwitch(change); });

    CHECK(std::ranges::none_of(normal, isSwitch));
    CHECK_FALSE(switched.empty());
    for (const auto& change : switched) {
        CHECK(change.unit != workshop.idOf("amp.sparklingClean"));
        CHECK(change.unit != workshop.idOf("cabinet.openBack1x12"));
    }
}

TEST_CASE(
    "Variations of a split leave the path mixes and other scenes alone", "[model][variations][slow]"
) {
    Workshop workshop{{unit("drive.midPushOverdrive")}};
    workshop.rig.addSplit(std::nullopt);
    workshop.rig.addUnit("amp.sparklingClean", {0, 0, 0});
    workshop.rig.addUnit("cabinet.openBack1x12", {1, 0, 0});
    workshop.rig.addUnit("amp.sparklingClean", {0, 0, 1});
    workshop.rig.addUnit("cabinet.openBack1x12", {1, 0, 1});
    workshop.rig.selectScene(3);

    const auto set = workshop.make({.reach = 0.3F, .maySwitch = true});

    REQUIRE_FALSE(set.variations.empty());
    for (const auto& variation : set.variations) {
        CHECK(variation.scene == 3);
    }
    for (const auto& change : allChanges(set)) {
        CHECK_FALSE(workshop.unit(change.unit).isPathMix);
    }
}

TEST_CASE("Every unit can be varied by its description alone", "[model][variations][slow]") {
    for (const auto* description : valtor::engine::allUnitDescriptions()) {
        const Workshop workshop{{unit(std::string{description->id}), unit("utility.level")}};
        CAPTURE(description->id);

        const auto set = makeVariations(
            {.rig = workshop.rig.snapshot(),
             .limits = {.reach = 0.4F, .maySwitch = true},
             .count = 1}
        );

        for (const auto& change : allChanges(set)) {
            CHECK(change.after != change.before);
            if (change.knob != nullptr) {
                CHECK(change.after >= change.knob->minimum);
                CHECK(change.after <= change.knob->maximum);
            }
            if (change.knob != nullptr && !change.knob->choices.empty()) {
                CHECK(change.after == std::round(change.after));
            }
        }
    }
}

TEST_CASE("An amp without a cabinet is matched with its master knob", "[model][variations][slow]") {
    const Workshop workshop{{unit("amp.sparklingClean")}};

    const auto set = makeVariations({.rig = workshop.rig.snapshot(), .limits = {.reach = 0.3F}});

    CHECK(set.variations.size() == 4);
}

TEST_CASE("Problems with variations have a reason", "[model][variations][slow]") {
    const Workshop workshop{{unit("amp.sparklingClean")}};
    const auto amp = workshop.idOf("amp.sparklingClean");

    CHECK(workshop.make({.lockedUnits = {amp}}).problem == VariationProblem::nothingToChange);
    CHECK(Workshop{RigUnits{}}.make().problem == VariationProblem::nothingToChange);
}

TEST_CASE("A silent rig has no variations", "[model][variations][slow]") {
    Workshop workshop{{unit("amp.sparklingClean")}};
    workshop.rig.setParameter(workshop.idOf("amp.sparklingClean"), 0, 0.0F); // Volume.

    const auto set = workshop.make();

    CHECK(set.variations.empty());
    CHECK(set.problem == VariationProblem::rigIsSilent);
}

TEST_CASE("Making variations can be cancelled", "[model][variations][slow]") {
    const Workshop workshop{defaultRig().units};
    // NOLINTNEXTLINE(misc-const-correctness): MSVC can only stop one that can change.
    std::stop_source source;
    source.request_stop();

    const auto set = makeVariations({.rig = workshop.rig.snapshot()}, source.get_token());

    CHECK(set.variations.empty());
}

TEST_CASE("Variations fit until the rig they were made for changes", "[model][variations][slow]") {
    Workshop workshop{defaultRig().units};
    const auto amp = workshop.idOf("amp.sparklingClean");
    workshop.rig.assignAutomation(amp, 0);
    const VariationSet set{.original = workshop.rig.snapshot(), .variations = {}};

    workshop.rig.setParameter(amp, 0, 1.0F); // The DAW moves this one.
    workshop.rig.renameScene(0, "Verse");
    CHECK(set.fits(workshop.rig.snapshot()));

    workshop.rig.setParameter(amp, 1, 1.0F);
    CHECK_FALSE(set.fits(workshop.rig.snapshot()));
}

TEST_CASE("Variations don't fit a rig with other modulators", "[model][variations][slow]") {
    Workshop workshop{defaultRig().units};
    const auto amp = workshop.idOf("amp.sparklingClean");
    const auto lfo = workshop.rig.addModulator(valtor::engine::ModulatorKind::lfo);
    REQUIRE(lfo.has_value());
    const VariationSet set{.original = workshop.rig.snapshot(), .variations = {}};
    CHECK(set.fits(workshop.rig.snapshot()));

    REQUIRE(workshop.rig.setModulation(amp, 0, *lfo, 0.5F));

    CHECK_FALSE(set.fits(workshop.rig.snapshot()));
}
