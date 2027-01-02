#include "engine/units/utility/LevelUnit.h"
#include "model/library/TextFile.h"
#include "standalone/recorder/TakeDesk.h"
#include "tests/support/RecordingStudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>

using Catch::Matchers::WithinAbs;
using valtor::standalone::TakeDesk;
using valtor::standalone::TakePlayer;
using valtor::tests::readSound;
using valtor::tests::RecordingStudio;
using valtor::tests::waitUntil;
using Question = TakeDesk::Question;

namespace {

/// A rig that only changes the level.
valtor::model::RigUnits levelRig(float decibels) {
    return {{.unitId = "utility.level", .parameters = {{"level", decibels}}, .file = {}}};
}

const valtor::model::Take& firstTake(const RecordingStudio& studio) {
    REQUIRE_FALSE(studio.shelf->session().takes.empty());
    return studio.shelf->session().takes.front();
}

juce::File dryFile(const RecordingStudio& studio) {
    return valtor::standalone::toFile(studio.shelf->filesOf(firstTake(studio)).dry);
}

} // namespace

TEST_CASE("TakeDesk records a take with its rig into a new session", "[app][recorder]") {
    RecordingStudio studio;
    studio.processor.rigController().restore(levelRig(6.0F));

    studio.recordTake();

    const auto& take = firstTake(studio);
    const auto files = studio.shelf->filesOf(take);
    const auto dry = readSound(valtor::standalone::toFile(files.dry));
    const auto wet = readSound(valtor::standalone::toFile(files.wet));
    CHECK(take.lengthSeconds >= 0.1);
    REQUIRE((dry.size() == 1 && wet.size() == 2 && dry[0].size() == wet[0].size()));
    CHECK_THAT(dry[0].back(), WithinAbs(0.25, 1e-6));
    CHECK_THAT(wet[0].back(), WithinAbs(0.25 * 1.9953, 1e-3));
    const auto rig = valtor::model::rigStateFromJson(
        valtor::model::readTextFile(files.rig).value_or(std::string{})
    );
    REQUIRE(rig);
    CHECK(rig->units == studio.processor.rigController().state());
    CHECK_FALSE(std::filesystem::exists(files.unfinished));
    CHECK_FALSE(studio.desk->notice().isWarning);
}

TEST_CASE("TakeDesk asks to turn the sound on before recording", "[app][recorder]") {
    RecordingStudio studio; // The device hasn't played yet.

    studio.desk->toggleRecording();

    CHECK_FALSE(studio.desk->isRecording());
    CHECK(studio.desk->notice().isWarning);
    CHECK_FALSE(studio.sessionsFolder().exists());
}

TEST_CASE("TakeDesk plays a dry take through the live rig", "[app][recorder]") {
    RecordingStudio studio;
    studio.guitarLevel = 0.5F;
    studio.recordTake(0.3);
    studio.guitarLevel = 0.01F;
    studio.processor.rigController().restore(levelRig(-6.0F));

    studio.desk->togglePlaying(firstTake(studio), TakePlayer::Mode::throughRig);
    studio.playUntil([&] { return studio.desk->player().positionSeconds() > 0.1; });

    CHECK(studio.desk->playingTake() == firstTake(studio).folder);
    CHECK_THAT(studio.left.back(), WithinAbs(0.5 * 0.5012, 1e-3));
}

TEST_CASE("TakeDesk loads the rig of a take and brings back the old one", "[app][recorder]") {
    RecordingStudio studio;
    auto& rig = studio.processor.rigController();
    rig.restore(levelRig(6.0F));
    studio.recordTake();
    rig.restore(levelRig(-12.0F));
    const auto own = rig.state();

    studio.desk->loadRig(firstTake(studio));
    const auto loaded = rig.state();
    REQUIRE(studio.desk->notice().question == Question::bringBackRig);
    studio.desk->answer(true);

    CHECK(loaded != own);
    CHECK_THAT(loaded.start.front().parameters.at("level"), WithinAbs(6.0, 1e-3));
    CHECK(rig.state() == own);
}

TEST_CASE("A take stores the variation that was heard while recording", "[app][recorder]") {
    RecordingStudio studio;
    auto& rig = studio.processor.rigController();
    rig.restore(levelRig(6.0F));
    const auto unit = rig.units().front();
    studio.processor.variationAudition().listenTo({
        .scene = 0,
        .changes = {{
            .unit = unit.instanceId,
            .control = 0,
            .knob = &unit.description->parameters[0],
            .before = 6.0F,
            .after = -3.0F,
        }},
    });

    studio.recordTake();

    const auto json = valtor::model::readTextFile(studio.shelf->filesOf(firstTake(studio)).rig);
    const auto stored = valtor::model::rigStateFromJson(json.value_or(std::string{}));
    REQUIRE(stored);
    CHECK_THAT(stored->units.start.front().parameters.at("level"), WithinAbs(-3.0, 1e-3));
}

TEST_CASE("TakeDesk keeps the live rig if that of a take is damaged", "[app][recorder]") {
    RecordingStudio studio;
    studio.recordTake();
    REQUIRE(valtor::model::writeTextFile(studio.shelf->filesOf(firstTake(studio)).rig, "{"));
    studio.processor.rigController().restore(levelRig(3.0F));
    const auto own = studio.processor.rigController().state();

    studio.desk->loadRig(firstTake(studio));

    CHECK(studio.desk->notice().isWarning);
    CHECK(studio.processor.rigController().state() == own);
}

TEST_CASE("TakeDesk exports a take again without disturbing the live rig", "[app][recorder]") {
    RecordingStudio studio;
    studio.recordTake(0.3);
    studio.processor.rigController().restore(levelRig(6.0F));
    constexpr double liveLevel = 0.25 * 1.9953;
    const auto liveError = [&] { return std::abs(studio.left.back() - liveLevel); };
    // The new rig fades in first.
    studio.playUntil([&] { return liveError() < 1e-3; });
    const auto destination = studio.sessionsFolder().getChildFile("new sound.wav");

    studio.desk->exportTake(firstTake(studio), destination, true);
    double largestError = 0.0;
    studio.playUntil([&] {
        largestError = std::max(largestError, liveError());
        return !studio.desk->exportProgress();
    });
    studio.desk->update();

    const auto sound = readSound(destination);
    REQUIRE((sound.size() == 2 && sound[0].size() > 9600));
    CHECK_THAT(sound[0][9000], WithinAbs(liveLevel, 1e-3));
    CHECK(largestError < 1e-3);
    CHECK_FALSE(studio.desk->notice().isWarning);
}

TEST_CASE("TakeDesk never exports over the recording itself", "[app][recorder]") {
    RecordingStudio studio;
    studio.recordTake();
    const auto length = dryFile(studio).getSize();

    studio.desk->exportTake(firstTake(studio), dryFile(studio), false);

    CHECK_FALSE(studio.desk->exportProgress());
    CHECK(studio.desk->notice().isWarning);
    CHECK(dryFile(studio).getSize() == length);
}

TEST_CASE("TakeDesk moves a deleted take to the trash", "[app][recorder]") {
    RecordingStudio studio;
    studio.recordTake();
    const auto dry = dryFile(studio);

    studio.desk->removeTake(firstTake(studio));

    CHECK(studio.shelf->session().takes.empty());
    CHECK_FALSE(dry.exists());
    CHECK(std::filesystem::exists(studio.folder.path() / "trash" / "take" / "dry.wav"));
}

TEST_CASE("TakeDesk asks before it deletes a take without a trash", "[app][recorder]") {
    RecordingStudio studio;
    studio.hasTrash = false;
    studio.recordTake();
    const auto dry = dryFile(studio);

    studio.desk->removeTake(firstTake(studio));
    REQUIRE(studio.desk->notice().question == Question::deleteTakeForGood);
    studio.desk->answer(false);
    CHECK(dry.exists());
    CHECK(studio.shelf->session().takes.size() == 1);

    studio.desk->removeTake(firstTake(studio));
    studio.desk->answer(true);
    CHECK_FALSE(dry.exists());
    CHECK(studio.shelf->session().takes.empty());
}

TEST_CASE("TakeDesk saves a take that is recorded while the app closes", "[app][recorder]") {
    RecordingStudio studio;
    studio.playBlock();
    studio.desk->toggleRecording();
    studio.playUntil([&] { return studio.desk->recorder().seconds() >= 0.1; });

    studio.closeDesk();
    studio.openDesk();

    CHECK(firstTake(studio).lengthSeconds >= 0.1);
    CHECK(studio.shelf->unfinishedTakes().empty());
}

TEST_CASE("TakeDesk offers a take again after a crash", "[app][recorder]") {
    RecordingStudio studio;
    studio.recordTake();
    studio.closeDesk();
    // What a crash leaves: files and their mark, but nothing in the session.
    const auto sessions =
        valtor::model::findSessions(std::filesystem::path{studio.folder.path() / "sessions"});
    REQUIRE(sessions.size() == 1);
    auto session = sessions[0].load();
    REQUIRE(session);
    auto lost = session->takes.front();
    lost.lengthSeconds = 0.0;
    session->takes.clear();
    REQUIRE(sessions[0].save(*session));
    REQUIRE(valtor::model::writeTextFile(sessions[0].filesOf(lost).unfinished, toJson(lost)));

    SECTION("and keeps it") {
        studio.openDesk();
        REQUIRE(studio.desk->notice().question == Question::keepUnfinishedTake);
        studio.desk->answer(true);

        CHECK(firstTake(studio).lengthSeconds >= 0.1);
        CHECK(studio.shelf->unfinishedTakes().empty());
        CHECK(studio.desk->notice().question == Question::none);
    }
    SECTION("and deletes it") {
        studio.openDesk();
        studio.desk->answer(false);

        CHECK(studio.shelf->unfinishedTakes().empty());
        CHECK_FALSE(std::filesystem::exists(sessions[0].filesOf(lost).folder));
    }
}

TEST_CASE("TakeDesk refuses to record on a full disk", "[app][recorder]") {
    RecordingStudio studio;
    studio.freeBytes = 1000;
    studio.playBlock();

    studio.desk->toggleRecording();
    studio.playUntil([&] { return !studio.desk->isRecording(); });

    CHECK(studio.desk->notice().isWarning);
    CHECK(studio.shelf->session().takes.empty());
    CHECK(studio.desk->secondsLeftOnDisk() <= 0.0);
}

TEST_CASE("TakeDesk counts in and keeps the clicks out of the take", "[app][recorder]") {
    RecordingStudio studio;
    studio.guitarLevel = 0.0F;
    studio.metronome.setTempo(300.0);
    studio.metronome.setVolumeDb(0.0F);
    studio.metronome.setOn(true);
    studio.desk->recorder().startCue().setCountInBars(1);
    studio.playBlock();
    float loudestClick = 0.0F;

    studio.desk->toggleRecording();
    studio.playUntil([&] { return studio.desk->recorder().startCue().beatsLeft() > 0; });
    CHECK(studio.desk->recorder().isWaiting());
    CHECK_FALSE(studio.sessionsFolder().exists());
    studio.playUntil([&] {
        loudestClick = std::max(loudestClick, std::ranges::max(studio.left));
        return studio.desk->recorder().seconds() > 0.5;
    });
    studio.desk->toggleRecording();
    studio.playUntil([&] { return !studio.desk->isRecording(); });

    CHECK(loudestClick > 0.1F);
    const auto wet =
        readSound(valtor::standalone::toFile(studio.shelf->filesOf(firstTake(studio)).wet));
    REQUIRE((wet.size() == 2 && wet[0].size() > 24000));
    CHECK(std::ranges::all_of(wet[0], [](float sample) { return sample == 0.0F; }));
    CHECK(std::ranges::all_of(wet[1], [](float sample) { return sample == 0.0F; }));
}

TEST_CASE("TakeDesk cancels a recording that waits and leaves no files", "[app][recorder]") {
    RecordingStudio studio;
    studio.guitarLevel = 0.0F;
    studio.desk->recorder().startCue().setStartOnFirstNote();
    studio.playBlock();
    studio.desk->toggleRecording();
    studio.playUntil([&] { return studio.desk->recorder().isWaiting(); });

    SECTION("by the user") {
        studio.desk->toggleRecording();
        studio.playUntil([&] { return !studio.desk->isRecording(); });
        CHECK_FALSE(studio.desk->notice().isWarning);
    }
    SECTION("by closing the app") {
        studio.closeDesk();
    }

    CHECK_FALSE(studio.sessionsFolder().exists());
}
