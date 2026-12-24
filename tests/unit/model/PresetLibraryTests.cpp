#include "model/library/BuiltInPresets.h"
#include "model/library/PresetLibrary.h"
#include "model/library/TextFile.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>

using namespace valtor::model;
using valtor::tests::TemporaryFolder;

namespace {

Preset named(std::string name) {
    return {.name = std::move(name), .tags = {"test"}, .units = {}};
}

std::vector<PresetEntry> userPresets(const PresetLibrary& library) {
    auto presets = library.presets();
    std::erase_if(presets, [](const PresetEntry& entry) { return entry.isBuiltIn(); });
    return presets;
}

} // namespace

TEST_CASE("An empty library offers the built-in presets", "[model][library]") {
    const TemporaryFolder folder;
    const PresetLibrary library{folder.path() / "missing"};

    CHECK(library.presets().size() == builtInPresets().size());
}

TEST_CASE("Saved presets are listed by folder and name", "[model][library]") {
    const TemporaryFolder folder;
    const PresetLibrary library{folder.path()};

    REQUIRE(library.save(named("B"), "Songs", false) == SaveResult::saved);
    REQUIRE(library.save(named("A"), "Songs", false) == SaveResult::saved);
    REQUIRE(library.save(named("Z"), "", false) == SaveResult::saved);

    const auto presets = userPresets(library);
    REQUIRE(presets.size() == 3);
    CHECK(presets[0].preset == named("Z"));
    CHECK(presets[1].preset == named("A"));
    CHECK(presets[2].preset == named("B"));
    CHECK(presets[2].folder == "Songs");
}

TEST_CASE("A preset is replaced only on request", "[model][library]") {
    const TemporaryFolder folder;
    const PresetLibrary library{folder.path()};
    auto preset = named("A");
    REQUIRE(library.save(preset, "", false) == SaveResult::saved);
    preset.tags = {"new"};

    CHECK(library.save(preset, "", false) == SaveResult::alreadyExists);
    CHECK(userPresets(library).front().preset == named("A"));
    CHECK(library.save(preset, "", true) == SaveResult::saved);
    CHECK(userPresets(library).front().preset == preset);
}

TEST_CASE("Preset names can't leave the library folder", "[model][library]") {
    const TemporaryFolder folder;
    const PresetLibrary library{folder.path() / "library"};

    CHECK(library.save(named(".."), "", false) == SaveResult::unusableName);
    CHECK(library.save(named("A"), "..", false) == SaveResult::unusableName);
    REQUIRE(library.save(named("../../A"), "../B", false) == SaveResult::saved);

    CHECK(userPresets(library).size() == 1);
}

TEST_CASE("Damaged preset files are skipped", "[model][library]") {
    const TemporaryFolder folder;
    const PresetLibrary library{folder.path()};
    REQUIRE(writeTextFile(folder.path() / "bad.valtorpreset", "{"));
    REQUIRE(writeTextFile(folder.path() / "notes.txt", toJson(named("A"))));

    CHECK(userPresets(library).empty());
}

TEST_CASE("Only the user's own presets can be removed", "[model][library]") {
    const TemporaryFolder folder;
    const PresetLibrary library{folder.path()};
    REQUIRE(library.save(named("A"), "", false) == SaveResult::saved);

    CHECK_FALSE(library.remove(library.presets().front()));
    CHECK(library.remove(userPresets(library).front()));

    CHECK(userPresets(library).empty());
}

TEST_CASE("Importing copies a preset and never replaces one", "[model][library]") {
    const TemporaryFolder folder;
    const PresetLibrary library{folder.path() / "library"};
    const auto file = folder.path() / "download.valtorpreset";
    REQUIRE(writeTextFile(file, toJson(named("Shared"))));

    CHECK(library.import(file) == SaveResult::saved);
    CHECK(library.import(file) == SaveResult::alreadyExists);
    CHECK(library.import(folder.path() / "missing") == SaveResult::failed);
    CHECK(userPresets(library).front().preset == named("Shared"));
}
