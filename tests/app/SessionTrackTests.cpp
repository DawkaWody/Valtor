#include "standalone/recorder/SessionTrack.h"
#include "tests/support/RecordingStudio.h"
#include "tests/support/TrackFiles.h"
#include "tests/support/TrackListening.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

using valtor::model::BackingTrack;
using valtor::model::Session;
using valtor::standalone::BackingTrackPlayer;
using valtor::standalone::SessionTrack;
using valtor::standalone::TrackProblem;
using namespace valtor::tests;

namespace {

/// The part of the app that keeps sessions and backing tracks together.
struct Rig {
    Rig() { open(); }

    ~Rig() { close(); }

    Rig(const Rig&) = delete;
    Rig& operator=(const Rig&) = delete;
    Rig(Rig&&) = delete;
    Rig& operator=(Rig&&) = delete;

    void open() {
        player = std::make_unique<BackingTrackPlayer>();
        sessionTrack = std::make_unique<SessionTrack>(*studio.desk, *player);
    }

    void close() {
        sessionTrack.reset();
        player.reset();
    }

    void restart() {
        close();
        studio.closeDesk();
        studio.openDesk();
        open();
        waitForFile(*player);
    }

    /// Opens a short track from outside the session.
    juce::File openTrack(const juce::String& name) {
        const auto file = toFile(studio.folder.path()).getChildFile(name);
        const auto tone = trackTone(440.0, 48000.0, 2.0);
        writeTrack(file, 48000.0, tone, tone);
        player->open(file);
        waitForFile(*player);
        return file;
    }

    /// Long enough for a change to be saved.
    void wait() const {
        sessionTrack->update();
        sessionTrack->update();
    }

    [[nodiscard]] const Session& session() const { return studio.shelf->session(); }

    RecordingStudio studio;
    std::unique_ptr<BackingTrackPlayer> player;
    std::unique_ptr<SessionTrack> sessionTrack;
};

} // namespace

TEST_CASE("A session brings its backing track back at the next start", "[app][recorder]") {
    Rig rig;
    const auto file = rig.openTrack(juce::String::fromUTF8("Bl\xC3\xA4ser.wav"));
    rig.player->setLoopStart(0.5);
    rig.player->setLoopEnd(1.5);
    rig.player->setLooping(true);
    rig.player->setTuning({.speedPercent = 80, .semitones = -1});
    rig.player->setVolume(-12.5F);
    const auto before = rig.player->state();

    rig.restart();

    const auto after = rig.player->state();
    CHECK(after.file == file);
    CHECK(rig.player->status().file == file);
    CHECK(after.loopStartSeconds == before.loopStartSeconds);
    CHECK(after.loopEndSeconds == before.loopEndSeconds);
    CHECK(after.isLooping);
    CHECK(after.tuning == before.tuning);
    CHECK(after.volumeDb == -12.5F);
    CHECK_FALSE(rig.player->isPlaying());
}

TEST_CASE("Every session has its own backing track", "[app][recorder]") {
    Rig rig;
    const auto first = rig.openTrack("first.wav");
    rig.studio.shelf->startNew();
    CHECK(rig.player->state().file == juce::File{});
    const auto second = rig.openTrack("second.wav");
    rig.player->setPlaying(true);

    REQUIRE(rig.studio.shelf->open(0));
    waitForFile(*rig.player);
    CHECK(rig.player->state().file == first);
    CHECK_FALSE(rig.player->isPlaying());
    REQUIRE(rig.studio.shelf->open(1));
    waitForFile(*rig.player);
    CHECK(rig.player->state().file == second);
}

TEST_CASE("A backing track is saved once its settings stay as they are", "[app][recorder]") {
    Rig rig;
    rig.wait();
    CHECK_FALSE(rig.studio.sessionsFolder().exists()); // Looking around leaves nothing behind.
    rig.openTrack("a.wav");
    rig.wait();
    REQUIRE(rig.session().backingTrack);

    rig.player->setVolume(-20.0F);
    rig.sessionTrack->update();
    CHECK(rig.session().backingTrack->volumeDb == BackingTrack::defaultVolumeDb);
    rig.sessionTrack->update();
    CHECK(rig.session().backingTrack->volumeDb == -20.0);
}

TEST_CASE("A session keeps a backing track whose file is missing", "[app][recorder]") {
    Rig rig;
    const auto file = rig.openTrack("a.wav");
    rig.player->setLoopEnd(1.5);
    rig.player->setTuning({.speedPercent = 80, .semitones = 0});
    rig.wait();
    const auto before = rig.session().backingTrack;
    REQUIRE(file.deleteFile());

    rig.restart();

    CHECK(rig.player->status().problem == TrackProblem::missing);
    CHECK(rig.player->status().problemFile == file);
    CHECK(rig.session().backingTrack == before);
    rig.player->setVolume(-30.0F);
    rig.wait();
    REQUIRE(rig.session().backingTrack);
    CHECK(rig.session().backingTrack->file == before->file);
    CHECK(rig.session().backingTrack->loopEndSeconds == before->loopEndSeconds);
    CHECK(rig.session().backingTrack->speedPercent == 80);
}

TEST_CASE("A backing track inside the session's folder moves with it", "[app][recorder]") {
    Rig rig;
    REQUIRE(rig.studio.shelf->edit([](Session& session) { session.notes = "Riff"; }));
    const auto folder = rig.studio.shelf->openFolder();
    const auto inside = folder.getChildFile("drums.wav");
    REQUIRE(rig.openTrack("a.wav").copyFileTo(inside));

    rig.player->open(inside);
    waitForFile(*rig.player);
    rig.wait();
    CHECK(rig.session().backingTrack->file == "drums.wav");
    rig.restart();

    CHECK(rig.player->status().file == inside);
    CHECK(rig.session().backingTrack->file == "drums.wav");
}

#if !JUCE_WINDOWS
TEST_CASE("A backing track may have a backslash in its name", "[app][recorder]") {
    Rig rig;
    REQUIRE(rig.studio.shelf->edit([](Session& session) { session.notes = "Riff"; }));
    const auto inside = rig.studio.shelf->openFolder().getChildFile("a\\b.wav");
    REQUIRE(rig.openTrack("a.wav").copyFileTo(inside));

    rig.player->open(inside);
    waitForFile(*rig.player);
    rig.wait();
    rig.restart();

    CHECK(rig.player->status().file == inside);
}
#endif
