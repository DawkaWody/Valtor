#include "standalone/practice/TrackReader.h"

#include <algorithm>
#include <cassert>

namespace valtor::standalone {

namespace {

constexpr double fadeSeconds = 0.005;
/// Files that begin or end in the middle of a sound would click there.
constexpr double edgeSeconds = 0.002;
constexpr int minimumLoopInFades = 4;

std::int64_t framesIn(double seconds, int sampleRate) {
    return std::max(std::int64_t{1}, static_cast<std::int64_t>(seconds * sampleRate));
}

} // namespace

TrackReader::TrackReader(const BackingTrack& trackToRead) noexcept
    : track(trackToRead)
    , fadeLength(framesIn(fadeSeconds, trackToRead.sampleRate()))
    , edgeLength(framesIn(edgeSeconds, trackToRead.sampleRate())) {}

void TrackReader::restartAt(std::int64_t newPosition) noexcept {
    current = newPosition;
    fadeLeft = 0;
}

void TrackReader::jumpTo(std::int64_t newPosition) noexcept {
    assert(canJump());
    previous = current;
    current = newPosition;
    fadeLeft = fadeLength;
}

std::int64_t TrackReader::minimumLoop() const noexcept {
    return minimumLoopInFades * fadeLength;
}

void TrackReader::repeatLoop() noexcept {
    const std::int64_t length = loop.end - loop.start;
    if (length < minimumLoop() || !canJump()) {
        return;
    }
    const std::int64_t fadeStart = loop.end - fadeLength;
    // A jump that ended during the fade makes this one a little late.
    if (current >= loop.end + fadeLength) {
        jumpTo(loop.start);
    } else if (current >= fadeStart) {
        jumpTo(current - length);
    }
}

BackingTrack::Frame TrackReader::frameWithSoftEdges(std::int64_t index) const noexcept {
    auto frame = track.frame(index);
    // Until then the end is only an estimate.
    const std::int64_t toEnd = track.isFinished() ? track.length() - 1 - index : edgeLength;
    const std::int64_t distance = std::min(index, toEnd);
    if (distance >= 0 && distance < edgeLength) {
        const float gain = static_cast<float>(distance) / static_cast<float>(edgeLength);
        frame[0] *= gain;
        frame[1] *= gain;
    }
    return frame;
}

BackingTrack::Frame TrackReader::next() noexcept {
    repeatLoop();
    auto frame = frameWithSoftEdges(current++);
    if (fadeLeft > 0) {
        const auto old = frameWithSoftEdges(previous++);
        const float share = static_cast<float>(fadeLeft) / static_cast<float>(fadeLength);
        frame[0] += share * (old[0] - frame[0]);
        frame[1] += share * (old[1] - frame[1]);
        --fadeLeft;
    }
    return frame;
}

} // namespace valtor::standalone
