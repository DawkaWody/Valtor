#include "model/library/Favourites.h"
#include "model/library/TextFile.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>

using namespace valtor::model;
using valtor::tests::TemporaryFolder;

TEST_CASE("Favourites are remembered and can be removed", "[model][favourites]") {
    const TemporaryFolder folder;
    const auto file = folder.path() / "favourites.json";
    Favourites favourites{file};

    REQUIRE(favourites.toggle("a"));
    CHECK(Favourites{file}.contains("a"));
    REQUIRE(favourites.toggle("a"));
    CHECK_FALSE(Favourites{file}.contains("a"));
}

TEST_CASE("Two copies of Valtor keep each other's favourites", "[model][favourites]") {
    const TemporaryFolder folder;
    const auto file = folder.path() / "favourites.json";
    Favourites first{file};
    Favourites second{file};

    REQUIRE(first.toggle("a"));
    REQUIRE(second.toggle("b"));

    const Favourites reopened{file};
    CHECK(reopened.contains("a"));
    CHECK(reopened.contains("b"));
}

TEST_CASE("A damaged favourites file counts as empty", "[model][favourites]") {
    const TemporaryFolder folder;
    const auto file = folder.path() / "favourites.json";
    REQUIRE(writeTextFile(file, R"({"favourites": [1, {}, "a")"));

    CHECK_FALSE(Favourites{file}.contains("a"));
}
