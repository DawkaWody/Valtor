#include "standalone/recorder/SessionTrack.h"

#include <utility>

namespace valtor::standalone {

namespace {

constexpr int updatesPerSecond = 2;

} // namespace

SessionTrack::SessionTrack(TakeDesk& takeDesk, BackingTrackPlayer& backingTrackPlayer)
    : desk(takeDesk)
    , player(backingTrackPlayer) {
    desk.sessions().setCompanion({
        .beforeLeaving = [this] { save(played()); },
        .afterOpening = [this] { restore(); },
    });
    restore();
    startTimerHz(updatesPerSecond);
}

SessionTrack::~SessionTrack() {
    stopTimer();
    desk.sessions().setCompanion({});
    save(played());
}

void SessionTrack::restore() {
    const auto& track = desk.sessions().session().backingTrack;
    restoredPath.clear();
    restoredFile = juce::File{};
    if (track) {
        restoredPath = track->file;
        // Also accepts a path that is already absolute.
        restoredFile =
            desk.sessions().openFolder().getChildFile(juce::String::fromUTF8(track->file.c_str()));
        player.restore({
            .file = restoredFile,
            .loopStartSeconds = track->loopStartSeconds,
            .loopEndSeconds = track->loopEndSeconds,
            .isLooping = track->isLooping,
            .tuning = {.speedPercent = track->speedPercent, .semitones = track->semitones},
            .volumeDb = static_cast<float>(track->volumeDb),
        });
    } else {
        player.restore({.volumeDb = player.state().volumeDb});
    }
    saved = played();
    seen = saved;
    failed.reset();
}

void SessionTrack::update() {
    auto now = played();
    const bool isComplete = now == seen;
    seen = std::move(now);
    if (isComplete && seen != failed) {
        save(seen);
    }
}

void SessionTrack::save(const Track& track) {
    if (track == saved) {
        return;
    }
    desk.edit([&track](model::Session& session) { session.backingTrack = track; });
    if (desk.sessions().session().backingTrack == track) {
        saved = track;
        failed.reset();
    } else {
        failed = track;
    }
}

SessionTrack::Track SessionTrack::played() const {
    const auto state = player.state();
    if (state.file == juce::File{}) {
        return std::nullopt;
    }
    return model::BackingTrack{
        .file = pathFor(state.file),
        .loopStartSeconds = state.loopStartSeconds,
        .loopEndSeconds = state.loopEndSeconds,
        .isLooping = state.isLooping,
        .speedPercent = state.tuning.speedPercent,
        .semitones = state.tuning.semitones,
        .volumeDb = state.volumeDb,
    };
}

std::string SessionTrack::pathFor(const juce::File& file) const {
    if (file == restoredFile) {
        return restoredPath;
    }
    // Relative, so that the folder can be moved or copied as a whole.
    const auto folder = desk.sessions().openFolder();
    if (folder != juce::File{} && file.isAChildOf(folder)) {
        return file.getRelativePathFrom(folder)
            .replaceCharacter(juce::File::getSeparatorChar(), '/')
            .toStdString();
    }
    return file.getFullPathName().toStdString();
}

} // namespace valtor::standalone
