#pragma once

#include "standalone/practice/BackingTrackPlayer.h"
#include "standalone/recorder/TakeDesk.h"

#include <juce_events/juce_events.h>

#include <optional>

namespace valtor::standalone {

/// Keeps the backing track together with its session: opening a session brings its
/// track back, and changes to the track are saved with the open session. Only for the
/// interface thread.
///
/// A change is saved once nothing has moved for a moment, so that dragging a slider
/// doesn't write a file for every step, or when the session is left.
class SessionTrack final : private juce::Timer {
public:
    /// Both must outlive this object.
    SessionTrack(TakeDesk& takeDesk, BackingTrackPlayer& backingTrackPlayer);

    /// Saves the last changes.
    ~SessionTrack() override;
    SessionTrack(const SessionTrack&) = delete;
    SessionTrack& operator=(const SessionTrack&) = delete;
    SessionTrack(SessionTrack&&) = delete;
    SessionTrack& operator=(SessionTrack&&) = delete;

    /// Saves changes that are complete. Happens by itself regularly.
    void update();

private:
    using Track = std::optional<model::BackingTrack>;

    void timerCallback() override { update(); }

    void restore();
    void save(const Track& track);
    /// Nothing without a track.
    [[nodiscard]] Track played() const;
    [[nodiscard]] std::string pathFor(const juce::File& file) const;

    TakeDesk& desk;
    BackingTrackPlayer& player;
    /// What the player had when it was last compared with the session.
    Track saved;
    Track seen;
    /// Couldn't be saved. Tried again when it changes or the session is left.
    Track failed;
    /// The session's own words for its file, which stay as they are.
    std::string restoredPath;
    juce::File restoredFile;
};

} // namespace valtor::standalone
