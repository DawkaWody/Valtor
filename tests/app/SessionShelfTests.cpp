#include "standalone/recorder/SessionShelf.h"
#include "tests/support/SoundFiles.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>

using valtor::model::Session;
using valtor::standalone::SessionShelf;
using valtor::tests::TemporaryFolder;
using valtor::tests::toFile;

namespace {

struct Shelf {
    TemporaryFolder folder;
    juce::PropertiesFile settings{
        toFile(folder.path() / "test.settings"), juce::PropertiesFile::Options{}
    };
    juce::File root = toFile(folder.path() / "sessions");

    [[nodiscard]] SessionShelf open() {
        return SessionShelf{settings, root, [](const juce::File&) { return false; }};
    }
};

} // namespace

TEST_CASE("SessionShelf creates nothing before the first change", "[app][recorder]") {
    Shelf test;

    auto shelf = test.open();
    CHECK_FALSE(shelf.session().name.empty());
    CHECK(shelf.openIndex() == -1);
    CHECK_FALSE(test.root.exists());
    REQUIRE(shelf.edit([](Session& session) { session.tempo = 90.0; }));

    CHECK(shelf.openIndex() == 0);
    CHECK(test.root.getNumberOfChildFiles(juce::File::findDirectories) == 1);
}

TEST_CASE("SessionShelf opens the last session at the next start", "[app][recorder]") {
    Shelf test;
    {
        auto shelf = test.open();
        REQUIRE(shelf.edit([](Session& session) { session.name = "A"; }));
        shelf.startNew();
        REQUIRE(shelf.edit([](Session& session) { session.name = "B"; }));
        REQUIRE(shelf.open(0));
    }

    const auto shelf = test.open();

    CHECK(shelf.session().name == "A");
    CHECK(shelf.sessionNames().size() == 2);
}

TEST_CASE("SessionShelf gives every new session its own name", "[app][recorder]") {
    Shelf test;
    auto shelf = test.open();
    REQUIRE(shelf.edit([](Session& session) { session.notes = "First"; }));
    const auto first = shelf.session().name;

    shelf.startNew();

    CHECK(shelf.session().name != first);
    CHECK(shelf.session().notes.empty());
}

TEST_CASE("SessionShelf never touches sessions it can't read", "[app][recorder]") {
    Shelf test;
    const auto file = test.root.getChildFile("Future/session.json");
    REQUIRE(file.create().wasOk());
    const juce::String newer{R"({"formatVersion": 99, "name": "Future"})"};
    REQUIRE(file.replaceWithText(newer));

    auto shelf = test.open();
    REQUIRE(shelf.edit([](Session& session) { session.name = "Future"; }));

    CHECK(shelf.numUnreadable() == 1);
    CHECK(shelf.sessionNames() == juce::StringArray{"Future"});
    CHECK(file.loadFileAsString() == newer);
}

TEST_CASE("SessionShelf uses the folder that the user has chosen", "[app][recorder]") {
    Shelf test;
    const auto chosen = toFile(test.folder.path() / "elsewhere");
    {
        auto shelf = test.open();
        shelf.setRoot(chosen);
        REQUIRE(shelf.edit([](Session& session) { session.name = "Moved"; }));
    }

    const auto shelf = test.open();

    CHECK(shelf.root() == chosen);
    CHECK(shelf.session().name == "Moved");
    CHECK_FALSE(test.root.exists());
}

TEST_CASE("SessionShelf changes nothing if saving fails", "[app][recorder]") {
    Shelf test;
    REQUIRE(test.root.replaceWithText("A file in the way"));
    auto shelf = test.open();
    const auto before = shelf.session();

    CHECK_FALSE(shelf.edit([](Session& session) { session.notes = "Lost"; }));
    CHECK_FALSE(shelf.beginTake("{}"));

    CHECK(shelf.session() == before);
}
