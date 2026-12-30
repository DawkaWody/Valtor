#include "model/library/TextFile.h"
#include "model/session/SessionFolder.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>

using valtor::model::findSessions;
using valtor::model::readTextFile;
using valtor::model::Session;
using valtor::model::SessionFolder;
using valtor::model::writeTextFile;
using valtor::tests::TemporaryFolder;

TEST_CASE("SessionFolder never reuses the folder of another session", "[model][session]") {
    const TemporaryFolder parent;

    const auto first = SessionFolder::create(parent.path() / "new", {.name = "Riffs: 1/2"});
    const auto second = SessionFolder::create(parent.path() / "new", {.name = "Riffs: 1/2"});

    REQUIRE((first && second));
    CHECK(first->path().filename() == "Riffs_ 1_2");
    CHECK(second->path().filename() == "Riffs_ 1_2 2");
    CHECK(findSessions(parent.path() / "new").size() == 2);
    CHECK(first->load() == Session{.name = "Riffs: 1/2"});
}

TEST_CASE("SessionFolder lists a take once it is finished", "[model][session]") {
    const TemporaryFolder parent;
    Session session{.name = "Riffs"};
    const auto folder = SessionFolder::create(parent.path(), session);
    REQUIRE(folder);

    auto take = folder->beginTake("Take", "2026-12-30", "{\"rig\": 1}");
    REQUIRE(take);
    CHECK(folder->unfinishedTakes(session) == std::vector{*take});
    take->lengthSeconds = 2.0;
    REQUIRE(folder->finishTake(session, *take));

    CHECK(take->name == "Take 1");
    CHECK(session.takes == std::vector{*take});
    CHECK(folder->load() == session);
    CHECK(folder->unfinishedTakes(session).empty());
    CHECK(readTextFile(folder->filesOf(*take).rig) == "{\"rig\": 1}");
}

TEST_CASE("SessionFolder doesn't offer a listed take again", "[model][session]") {
    const TemporaryFolder parent;
    Session session{.name = "Riffs"};
    const auto folder = SessionFolder::create(parent.path(), session);
    REQUIRE(folder);
    const auto take = folder->beginTake("Take", {}, {});
    REQUIRE((take && folder->finishTake(session, *take)));

    // As after a crash between saving the session and removing the mark.
    REQUIRE(writeTextFile(folder->filesOf(*take).unfinished, toJson(*take)));

    CHECK(folder->unfinishedTakes(session).empty());
}

TEST_CASE("SessionFolder finds an unfinished take by an empty mark", "[model][session]") {
    const TemporaryFolder parent;
    const Session session{.name = "Riffs"};
    const auto folder = SessionFolder::create(parent.path(), session);
    REQUIRE(folder);
    const auto take = folder->beginTake("Take", {}, {});
    REQUIRE((take && writeTextFile(folder->filesOf(*take).unfinished, "")));

    const auto unfinished = folder->unfinishedTakes(session);

    REQUIRE(unfinished.size() == 1);
    CHECK(unfinished[0].folder == "take-1");
    CHECK(unfinished[0].name == "take-1");
}

TEST_CASE("SessionFolder numbers takes after all that exist", "[model][session]") {
    const TemporaryFolder parent;
    const auto folder = SessionFolder::create(parent.path(), {.name = "Riffs"});
    REQUIRE((folder && folder->beginTake("Take", {}, {})));

    const auto second = folder->beginTake("Take", {}, {});

    REQUIRE(second);
    CHECK(second->folder == "take-2");
}

TEST_CASE("SessionFolder reports a folder that can't be written", "[model][session]") {
    const TemporaryFolder parent;
    REQUIRE(writeTextFile(parent.path() / "file", "in the way"));

    CHECK_FALSE(SessionFolder::create(parent.path() / "file", {.name = "Riffs"}));
    CHECK_FALSE(SessionFolder{parent.path() / "missing"}.beginTake("Take", {}, {}));
    CHECK(findSessions(parent.path() / "missing").empty());
}
