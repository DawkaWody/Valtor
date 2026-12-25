#include "model/library/TextFile.h"
#include "model/settings/QualitySetting.h"
#include "tests/support/TemporaryFolder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <optional>

using valtor::engine::Quality;
using valtor::model::QualitySetting;
using valtor::model::writeTextFile;
using valtor::tests::TemporaryFolder;

TEST_CASE("Quality starts as normal, for exports too", "[model][quality]") {
    const TemporaryFolder folder;

    const QualitySetting setting{folder.path() / "quality.json"};

    CHECK(setting.forPlaying() == Quality::normal);
    CHECK(setting.forExport() == std::nullopt);
    CHECK(setting.current(true) == Quality::normal);
}

TEST_CASE("Quality is remembered", "[model][quality]") {
    const TemporaryFolder folder;
    const auto file = folder.path() / "new folder" / "quality.json";
    QualitySetting setting{file};

    REQUIRE(setting.chooseForPlaying(Quality::eco));
    REQUIRE(setting.chooseForExport(Quality::high));

    const QualitySetting reopened{file};
    CHECK(reopened.current(false) == Quality::eco);
    CHECK(reopened.current(true) == Quality::high);
}

TEST_CASE("An export follows the quality for playing until it has its own", "[model][quality]") {
    const TemporaryFolder folder;
    QualitySetting setting{folder.path() / "quality.json"};

    REQUIRE(setting.chooseForPlaying(Quality::high));
    CHECK(setting.current(true) == Quality::high);

    REQUIRE(setting.chooseForExport(Quality::normal));
    CHECK(setting.current(true) == Quality::normal);
    CHECK(setting.current(false) == Quality::high);
}

TEST_CASE("A damaged quality file means normal", "[model][quality]") {
    const auto* const text =
        GENERATE("", "[1]", R"({"playing": "eco")", R"({"playing": "best", "export": 7})");
    CAPTURE(text);
    const TemporaryFolder folder;
    const auto file = folder.path() / "quality.json";
    REQUIRE(writeTextFile(file, text));

    const QualitySetting setting{file};

    CHECK(setting.forPlaying() == Quality::normal);
    CHECK(setting.forExport() == std::nullopt);
}

TEST_CASE("A quality that can't be saved still works", "[model][quality]") {
    const TemporaryFolder folder;
    const auto occupied = folder.path() / "file";
    REQUIRE(writeTextFile(occupied, "not a folder"));
    QualitySetting setting{occupied / "quality.json"};

    CHECK_FALSE(setting.chooseForPlaying(Quality::eco));

    CHECK(setting.forPlaying() == Quality::eco);
}
