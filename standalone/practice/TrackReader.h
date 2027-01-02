#pragma once

#include "standalone/practice/BackingTrack.h"

#include <cstdint>

namespace valtor::standalone {

/// A section that repeats, in frames of the file. The end is not part of it.
struct TrackLoop {
    std::int64_t start = 0;
    std::int64_t end = 0;

    bool operator==(const TrackLoop&) const = default;
};

/// Reads a track frame by frame and fades over at jumps and at the end of a loop,
/// so that neither clicks. Used by the audio thread only.
///
/// A repeated section lasts exactly as long as it was set, which keeps the beat:
/// the fade is over when the end is reached, and lets the sound just before the
/// start in early.
class TrackReader {
public:
    /// The track must outlive this object.
    explicit TrackReader(const BackingTrack& trackToRead) noexcept;

    /// Continues elsewhere at once. Only while nothing is heard.
    void restartAt(std::int64_t newPosition) noexcept;

    /// Fades over to another place. Ask canJump() first.
    void jumpTo(std::int64_t newPosition) noexcept;

    [[nodiscard]] bool canJump() const noexcept { return fadeLeft == 0; }

    /// Ignored if the section is shorter than minimumLoop(). An empty one turns
    /// looping off. Play that is already past the end jumps to the start.
    void setLoop(TrackLoop newLoop) noexcept { loop = newLoop; }

    /// The shortest section that can repeat, in frames.
    [[nodiscard]] std::int64_t minimumLoop() const noexcept;

    [[nodiscard]] bool canRepeat(TrackLoop section) const noexcept {
        return section.end - section.start >= minimumLoop();
    }

    [[nodiscard]] BackingTrack::Frame next() noexcept;

    /// The frame that is read next.
    [[nodiscard]] std::int64_t position() const noexcept { return current; }

private:
    void repeatLoop() noexcept;
    [[nodiscard]] BackingTrack::Frame frameWithSoftEdges(std::int64_t index) const noexcept;

    const BackingTrack& track;
    std::int64_t fadeLength;
    std::int64_t edgeLength;
    TrackLoop loop;
    std::int64_t current = 0;
    /// The place that is fading out.
    std::int64_t previous = 0;
    std::int64_t fadeLeft = 0;
};

} // namespace valtor::standalone
