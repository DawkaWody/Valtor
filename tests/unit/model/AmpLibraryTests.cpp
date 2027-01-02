#include "engine/units/amp/CustomAmpUnit.h"
#include "engine/units/amp/SparklingCleanAmpUnit.h"
#include "model/library/AmpLibrary.h"
#include "model/library/TextFile.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace valtor::model;
using valtor::engine::CustomAmpUnit;
using valtor::engine::RigPlayer;
using valtor::engine::SparklingCleanAmpUnit;
using valtor::tests::TemporaryFolder;

namespace {

SavedAmp named(std::string name) {
    return {
        .name = std::move(name),
        .unitId = "amp.custom",
        .parameters = {{"gain", 7.5F}, {"powerTube", 3.0F}},
    };
}

std::vector<std::string> namesIn(const AmpLibrary& library) {
    std::vector<std::string> names;
    for (const auto& entry : library.amps()) {
        names.push_back(entry.amp.name);
    }
    return names;
}

using Names = std::vector<std::string>;

} // namespace

TEST_CASE("A saved amp comes back with all its settings", "[model][amps]") {
    const TemporaryFolder folder;
    RigPlayer player;
    RigController rig{player};
    const auto built = rig.addUnit("amp.custom", 0).value();
    rig.setParameter(built, CustomAmpUnit::gain, 8.5F);
    rig.setParameter(built, CustomAmpUnit::preamp, 2.0F);
    rig.setParameter(built, CustomAmpUnit::transformer, 1.0F);
    const AmpLibrary library{folder.path() / "amps"};

    REQUIRE(
        library.save(savedAmpFrom(rig.units().front(), "Żółty ♥ lead"), false) == SaveResult::saved
    );
    const auto amps = library.amps();
    REQUIRE(amps.size() == 1);
    REQUIRE(rig.addUnit(unitStateOf(amps.front().amp), 1).has_value());

    CHECK(amps.front().amp.name == "Żółty ♥ lead");
    CHECK(rig.units().back().description == rig.units().front().description);
    CHECK(rig.units().back().parameters == rig.units().front().parameters);
}

TEST_CASE("A saved amp is added to all scenes with the same settings", "[model][amps]") {
    RigPlayer player;
    RigController rig{player};
    rig.selectScene(3);

    REQUIRE(rig.addUnit(unitStateOf(named("A")), 0).has_value());

    CHECK(rig.units().front().parameters[CustomAmpUnit::gain] == 7.5F);
    rig.selectScene(0);
    CHECK(rig.units().front().parameters[CustomAmpUnit::gain] == 7.5F);
}

TEST_CASE("Saved amps are listed by name", "[model][amps]") {
    const TemporaryFolder folder;
    const AmpLibrary library{folder.path() / "missing at first"};
    CHECK(library.amps().empty());

    REQUIRE(library.save(named("B"), false) == SaveResult::saved);
    REQUIRE(library.save(named("A"), false) == SaveResult::saved);

    CHECK(namesIn(library) == Names{"A", "B"});
}

TEST_CASE("A saved amp is replaced only on request", "[model][amps]") {
    const TemporaryFolder folder;
    const AmpLibrary library{folder.path()};
    REQUIRE(library.save(named("A"), false) == SaveResult::saved);
    auto changed = named("A");
    changed.parameters["gain"] = 1.0F;

    CHECK(library.save(changed, false) == SaveResult::alreadyExists);
    CHECK(library.amps().front().amp == named("A"));
    CHECK(library.save(changed, true) == SaveResult::saved);
    CHECK(library.amps().front().amp == changed);
}

TEST_CASE("Renaming an amp keeps its settings and never replaces another", "[model][amps]") {
    const TemporaryFolder folder;
    const AmpLibrary library{folder.path()};
    REQUIRE(library.save(named("A"), false) == SaveResult::saved);
    REQUIRE(library.save(named("B"), false) == SaveResult::saved);

    CHECK(library.rename(library.amps().front(), "B") == SaveResult::alreadyExists);
    CHECK(library.rename(library.amps().front(), " . ") == SaveResult::unusableName);
    CHECK(namesIn(library) == Names{"A", "B"});
    CHECK(library.rename(library.amps().front(), "C") == SaveResult::saved);

    CHECK(namesIn(library) == Names{"B", "C"});
    CHECK(library.amps().back().amp == named("C"));
}

TEST_CASE("An amp can get a name that leads to the same file", "[model][amps]") {
    const TemporaryFolder folder;
    const AmpLibrary library{folder.path()};
    REQUIRE(library.save(named("A?"), false) == SaveResult::saved);

    CHECK(library.rename(library.amps().front(), "A*") == SaveResult::saved);

    CHECK(namesIn(library) == Names{"A*"});
}

TEST_CASE("Saved amps can be removed", "[model][amps]") {
    const TemporaryFolder folder;
    const AmpLibrary library{folder.path()};
    REQUIRE(library.save(named("A"), false) == SaveResult::saved);
    const auto entry = library.amps().front();

    CHECK(library.remove(entry));
    CHECK_FALSE(library.remove(entry));

    CHECK(library.amps().empty());
}

TEST_CASE("Amp names can't leave the library folder", "[model][amps]") {
    const TemporaryFolder folder;
    const AmpLibrary library{folder.path() / "amps"};

    CHECK(library.save(named(".."), false) == SaveResult::unusableName);
    REQUIRE(library.save(named("../A"), false) == SaveResult::saved);

    CHECK(library.amps().size() == 1);
}

TEST_CASE("Damaged and newer amp files are skipped", "[model][amps]") {
    const TemporaryFolder folder;
    const AmpLibrary library{folder.path()};
    const auto write = [&folder](const char* name, std::string_view text) {
        REQUIRE(writeTextFile(folder.path() / name, text));
    };
    write("broken.valtoramp", "{");
    write("list.valtoramp", "[]");
    write("newer.valtoramp", R"({"formatVersion": 2, "name": "A", "unit": "amp.custom"})");
    write("unnamed.valtoramp", R"({"formatVersion": 1, "unit": "amp.custom"})");
    write("unknown.valtoramp", R"({"formatVersion": 1, "name": "A", "unit": "amp.future"})");
    write("no-amp.valtoramp", R"({"formatVersion": 1, "name": "A", "unit": "delay.digital"})");
    write("other.txt", toJson(named("A")));

    CHECK(library.amps().empty());
}

TEST_CASE("Saved amps of version 1 load", "[model][amps][compatibility]") {
    const auto amp = savedAmpFromJson(R"({
      "formatVersion": 1,
      "name": "Small and early",
      "parameters": {"gain": 6.0, "powerTube": 3, "sag": "much", "futureKnob": 1.0, "mid": 900.0},
      "unit": "amp.custom"
    })");
    REQUIRE(amp.has_value());
    RigPlayer player;
    RigController rig{player};
    REQUIRE(rig.addUnit(unitStateOf(*amp), 0).has_value());

    const auto values = rig.units().front().parameters;
    CHECK(amp->name == "Small and early");
    CHECK(values[CustomAmpUnit::gain] == 6.0F);
    CHECK(values[CustomAmpUnit::powerTube] == 3.0F);
    CHECK(values[CustomAmpUnit::sag] == 5.0F);  // Damaged, so the default.
    CHECK(values[CustomAmpUnit::mid] == 10.0F); // Out of range, so clamped.
}

TEST_CASE("Rigs from before components play with the original parts", "[model][compatibility]") {
    const auto saved = rigStateFromJson(R"({
      "formatVersion": 2,
      "units": [
        {"id": "amp.sparklingClean", "bypassed": false, "parameters": {
          "volume": 7.0, "bass": 5.0, "mid": 5.0, "treble": 5.0, "presence": 3.0, "master": 5.0}}
      ]
    })");
    REQUIRE(saved.has_value());
    RigPlayer player;
    RigController rig{player};

    rig.restore(saved->units);

    const auto values = rig.units().front().parameters;
    const auto parameters = SparklingCleanAmpUnit::staticDescription().parameters;
    REQUIRE(values.size() == parameters.size());
    CHECK(values[SparklingCleanAmpUnit::volume] == 7.0F);
    for (std::size_t i = SparklingCleanAmpUnit::preampTube; i < parameters.size(); ++i) {
        CAPTURE(parameters[i].id);
        CHECK(values[i] == parameters[i].defaultValue);
    }
}
