#include "model/library/TextFile.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>

#include <iterator>

using namespace valtor::model;
using valtor::tests::TemporaryFolder;

TEST_CASE("File names are safe on Linux and Windows", "[model][files]") {
    CHECK(safeFileName("Warm Blues") == "Warm Blues");
    CHECK(safeFileName("AC/DC: \"live\"?") == "AC_DC_ _live__");
    CHECK(safeFileName("../../secret") == "_.._secret");
    CHECK(safeFileName("..").empty());
    CHECK(safeFileName(" name. ") == "name");
    CHECK(safeFileName("CON") == "_CON");
    CHECK(safeFileName("lpt1.txt") == "_lpt1.txt");
    CHECK(safeFileName("concert") == "concert");
    CHECK(safeFileName("Żółty") == "Żółty");
}

TEST_CASE("Long file names are cut between letters", "[model][files]") {
    std::string name = "a";
    for (int i = 0; i < 200; ++i) {
        name += "ż";
    }

    const auto safe = safeFileName(name);

    CHECK(safe.size() <= 120);
    CHECK(safe.size() % 2 == 1); // One byte for "a" and two for each other letter.
}

TEST_CASE("Writing replaces a file and leaves nothing else behind", "[model][files]") {
    const TemporaryFolder folder;
    const auto file = folder.path() / "new" / "file.txt";

    REQUIRE(writeTextFile(file, "first"));
    REQUIRE(writeTextFile(file, "second"));

    CHECK(readTextFile(file) == "second");
    CHECK(std::distance(std::filesystem::directory_iterator{file.parent_path()}, {}) == 1);
}

TEST_CASE("Writing reports failure when the folder can't be made", "[model][files]") {
    const TemporaryFolder folder;
    REQUIRE(writeTextFile(folder.path() / "file", "text"));

    CHECK_FALSE(writeTextFile(folder.path() / "file" / "below", "text"));
    CHECK_FALSE(readTextFile(folder.path() / "missing").has_value());
}
