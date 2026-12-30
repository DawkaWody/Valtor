#include "standalone/practice/TrackPlayback.h"

#include <algorithm>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr unsigned bitsPerPosition = 32;
constexpr std::uint64_t positionMask = 0xFFFF'FFFFU;
static_assert(BackingTrack::maximumFrames < 0xFFFF'FFFF);

/// Sound that must be ready beyond the current block. Enough to fade out in.
constexpr double reserveSeconds = 0.1;

} // namespace

TrackPlayback::TrackPlayback(std::shared_ptr<const BackingTrack> trackToPlay)
    : sound(std::move(trackToPlay))
    , reader(*sound) {}

void TrackPlayback::prepare(int deviceRate) {
    outputRate = deviceRate;
    for (auto& converter : converters) {
        converter.prepare(sound->sampleRate(), deviceRate, 0);
    }
}

void TrackPlayback::setLoop(TrackLoop loop) noexcept {
    const auto start = static_cast<std::uint64_t>(loop.start);
    const auto end = static_cast<std::uint64_t>(loop.end);
    packedLoop.store(start | (end << bitsPerPosition), std::memory_order_relaxed);
}

std::int64_t TrackPlayback::position() const noexcept {
    const std::int64_t wanted = requested.load(std::memory_order_relaxed);
    return wanted == nothing ? published.load(std::memory_order_relaxed) : wanted;
}

void TrackPlayback::update(bool isAudible) noexcept {
    const std::uint64_t packed = packedLoop.load(std::memory_order_relaxed);
    const auto start = static_cast<std::int64_t>(packed & positionMask);
    const auto end = static_cast<std::int64_t>(packed >> bitsPerPosition);
    reader.setLoop({.start = start, .end = std::min(end, sound->length())});

    if (isAudible && !reader.canJump()) {
        return; // The request waits until the last jump has faded over.
    }
    const std::int64_t wanted = requested.exchange(nothing, std::memory_order_relaxed);
    if (wanted == nothing) {
        return;
    }
    if (isAudible) {
        reader.jumpTo(wanted);
    } else {
        reader.restartAt(wanted);
        for (auto& converter : converters) {
            converter.reset(0);
        }
    }
    publishPosition();
}

bool TrackPlayback::canPlay(int numSamples) const noexcept {
    if (sound->isFinished()) {
        return true;
    }
    const double seconds = reserveSeconds + static_cast<double>(numSamples) / outputRate;
    const auto needed = static_cast<std::int64_t>(seconds * sound->sampleRate());
    return reader.position() + needed < sound->numReady();
}

BackingTrack::Frame TrackPlayback::nextAtFileRate() noexcept {
    // Changing speed and pitch independently belongs here: between the reader,
    // whose jumps and loops are already free of clicks, and the conversion to the
    // device's sample rate.
    return reader.next();
}

BackingTrack::Frame TrackPlayback::next() noexcept {
    while (!converters[0].hasOutput()) {
        const auto frame = nextAtFileRate();
        converters[0].push(frame[0]);
        converters[1].push(frame[1]);
    }
    return {converters[0].next(), converters[1].next()};
}

bool TrackPlayback::isAtEnd() const noexcept {
    // The converter still holds the last samples when the reader has reached the end.
    return sound->isFinished() &&
           reader.position() > sound->length() + std::int64_t{2} * converters[0].lookAhead();
}

void TrackPlayback::publishPosition() noexcept {
    const auto position = std::clamp(reader.position(), std::int64_t{0}, sound->length());
    published.store(position, std::memory_order_relaxed);
}

} // namespace valtor::standalone
