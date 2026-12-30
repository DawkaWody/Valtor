#include "model/session/Session.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <string>

using Catch::Matchers::WithinAbs;
using valtor::model::BackingTrack;
using valtor::model::Session;
using valtor::model::sessionFromJson;
using valtor::model::Take;

TEST_CASE("Session survives saving and loading", "[model][session]") {
    const Session session{
        .name = "Blues in A \xC3\xA4",
        .tempo = 92.5,
        .notes = "Two lines\nof notes",
        .backingTrack =
            BackingTrack{
                .file = "drums.wav",
                .loopStartSeconds = 12.25,
                .loopEndSeconds = 20.5,
                .isLooping = true,
                .speedPercent = 75,
                .semitones = -3,
                .volumeDb = -9.5,
            },
        .takes = {
            {.folder = "take-1",
             .name = "Clean",
             .recordedAt = "2026-12-30T18:05:00+01:00",
             .lengthSeconds = 12.5,
             .rating = 4},
            {.folder = "take-3", .name = "Loud"},
        },
    };

    const auto loaded = sessionFromJson(toJson(session));

    REQUIRE(loaded);
    CHECK(*loaded == session);
}

TEST_CASE("Session loads a file of format version 1", "[model][session][compatibility]") {
    const auto loaded = sessionFromJson(R"({
        "formatVersion": 1, "name": "Riffs", "tempo": 140.0, "notes": "Drop D",
        "backingTrack": {"file": "drums.wav"}, "somethingNew": 7,
        "takes": [{"folder": "take-2", "name": "Best", "rating": 5, "lengthSeconds": 3.5,
                   "recordedAt": "2026-12-30T18:05:00+01:00"}]})");

    REQUIRE(loaded);
    CHECK(loaded->name == "Riffs");
    CHECK_THAT(loaded->tempo, WithinAbs(140.0, 1e-9));
    CHECK(loaded->notes == "Drop D");
    CHECK(loaded->backingTrack == BackingTrack{.file = "drums.wav"});
    REQUIRE(loaded->takes.size() == 1);
    CHECK(loaded->takes[0].rating == 5);
}

TEST_CASE(
    "Session gives backing tracks of older files normal settings", "[model][session][compatibility]"
) {
    // The first version only stored the file.
    const auto loaded = sessionFromJson(R"({
        "formatVersion": 1, "backingTrack": {"file": "drums.wav"}})");

    REQUIRE(loaded);
    REQUIRE(loaded->backingTrack);
    const auto& track = *loaded->backingTrack;
    CHECK(track.file == "drums.wav");
    CHECK(track.loopStartSeconds == 0.0);
    CHECK_FALSE(track.loopEndSeconds);
    CHECK_FALSE(track.isLooping);
    CHECK(track.speedPercent == 100);
    CHECK(track.semitones == 0);
    CHECK(track.volumeDb == -6.0);
}

TEST_CASE("Session clamps the settings of a backing track", "[model][session]") {
    const auto loaded = sessionFromJson(R"({"formatVersion": 1, "backingTrack": {
        "file": "a.wav", "loopStartSeconds": -5, "loopEndSeconds": -1, "isLooping": "yes",
        "speedPercent": 1e300, "semitones": -99, "volumeDb": 40}})");

    REQUIRE(loaded);
    const BackingTrack expected{
        .file = "a.wav",
        .speedPercent = BackingTrack::highestSpeed,
        .semitones = -BackingTrack::largestShift,
        .volumeDb = BackingTrack::highestVolumeDb,
    };
    CHECK(loaded->backingTrack == expected);
}

TEST_CASE("Session replaces unusable values", "[model][session]") {
    const auto loaded = sessionFromJson(R"({
        "formatVersion": 1, "name": 3, "tempo": 1e300, "notes": [], "backingTrack": "x",
        "takes": [{"folder": "take-1", "rating": -1e300, "lengthSeconds": -4}, 5, "text"]})");

    REQUIRE(loaded);
    CHECK(loaded->name.empty());
    CHECK_THAT(loaded->tempo, WithinAbs(Session::maximumTempo, 1e-9));
    CHECK_FALSE(loaded->backingTrack);
    REQUIRE(loaded->takes.size() == 1);
    CHECK(loaded->takes[0] == Take{.folder = "take-1", .name = "take-1"});
}

TEST_CASE("Session leaves out takes whose folder is outside or repeated", "[model][session]") {
    const auto loaded = sessionFromJson(R"({"formatVersion": 1, "takes": [
        {"folder": ".."}, {"folder": "../other"}, {"folder": "/home"}, {"folder": "a\\b"},
        {"folder": "C:"}, {"folder": ""}, {"name": "No folder"}, {"folder": "."},
        {"folder": "take-1", "name": "First"}, {"folder": "take-1", "name": "Second"}]})");

    REQUIRE(loaded);
    REQUIRE(loaded->takes.size() == 1);
    CHECK(loaded->takes[0].name == "First");
}

TEST_CASE("Session rejects damaged text and newer versions", "[model][session]") {
    CHECK_FALSE(sessionFromJson(""));
    CHECK_FALSE(sessionFromJson("[]"));
    CHECK_FALSE(sessionFromJson(R"({"name": "No version"})"));
    CHECK_FALSE(sessionFromJson(R"({"formatVersion": 2})"));
    CHECK_FALSE(sessionFromJson(R"({"formatVersion": 4294967297})"));
}
