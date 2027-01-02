#include "standalone/practice/TrackPlayback.h"

#include "standalone/practice/StereoFrame.h"

#include <algorithm>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr unsigned bitsPerPosition = 32;
constexpr std::uint64_t positionMask = 0xFFFF'FFFFU;
static_assert(BackingTrack::maximumFrames < 0xFFFF'FFFF);

/// Sound that must be decoded beyond the current block. A stretched reader is up to
/// 0.2 seconds ahead.
constexpr double reserveSeconds = 0.5;

constexpr double fadeSeconds = 0.01;

/// Changed sound can ring a little after the end of the track.
constexpr double ringingSeconds = 0.1;

/// A new reader works through its delay in small steps next to the one that is heard.
/// This many times as fast as playing, it takes about 30 ms at 48 kHz. Faster would
/// load small audio blocks too much.
constexpr int stepLength = 32;
constexpr int fastestWorkAhead = 3;
constexpr int slowestWorkAhead = 2;
constexpr int usualSampleRate = 48000;

} // namespace

TrackPlayback::TrackPlayback(std::shared_ptr<const BackingTrack> trackToPlay)
    : sound(std::move(trackToPlay))
    , direct(*sound)
    , stretched{StretchedReader{*sound}, StretchedReader{*sound}}
    // The work grows with the sample rate of the file.
    , workAhead(
          std::clamp(
              fastestWorkAhead * usualSampleRate / sound->sampleRate(),
              slowestWorkAhead,
              fastestWorkAhead
          )
      )
    , fadeLength(static_cast<int>(fadeSeconds * sound->sampleRate())) {}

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

void TrackPlayback::setTuning(TrackTuning tuning) noexcept {
    speedPercent.store(tuning.speedPercent, std::memory_order_relaxed);
    semitones.store(tuning.semitones, std::memory_order_relaxed);
}

TrackPlayback::Settings TrackPlayback::wantedSettings() const noexcept {
    const std::uint64_t packed = packedLoop.load(std::memory_order_relaxed);
    const auto start = static_cast<std::int64_t>(packed & positionMask);
    const auto end = static_cast<std::int64_t>(packed >> bitsPerPosition);
    return {
        .loop = {.start = start, .end = std::min(end, sound->length())},
        .tuning = {
            .speedPercent = speedPercent.load(std::memory_order_relaxed),
            .semitones = semitones.load(std::memory_order_relaxed)
        },
    };
}

std::int64_t TrackPlayback::position() const noexcept {
    const std::int64_t wanted = requested.load(std::memory_order_relaxed);
    return wanted == nothing ? published.load(std::memory_order_relaxed) : wanted;
}

void TrackPlayback::update(bool isAudible, int numSamples) noexcept {
    const auto wanted = wantedSettings();
    if (isAudible) {
        updateAudibly(wanted);
    } else {
        updateSilently(wanted, numSamples);
    }
}

void TrackPlayback::updateSilently(const Settings& wanted, int numSamples) noexcept {
    const std::int64_t seekPosition = requested.exchange(nothing, std::memory_order_relaxed);
    if (seekPosition != nothing) {
        startPosition = seekPosition;
    } else if (startPosition == nothing && (isChangingOver() || wanted != settings)) {
        startPosition = reached();
    }
    settings = wanted;
    if (startPosition != nothing && isDecoded(startPosition, numSamples)) {
        startAt(std::exchange(startPosition, nothing));
    }
    if (current != nullptr) {
        current->prepareAhead(workAhead * std::max(numSamples, stepLength));
    }
}

void TrackPlayback::startAt(std::int64_t position) noexcept {
    isWaiting = false;
    fadeLeft = 0;
    current = settings.tuning.isNormal() ? nullptr : &stretched[0];
    other = nullptr;
    start(current, position);
    for (auto& converter : converters) {
        converter.reset(0);
    }
}

void TrackPlayback::updateAudibly(const Settings& wanted) noexcept {
    if (isChangingOver() || startPosition != nothing) {
        return; // Requests wait until the last one is done.
    }
    const bool isSameKind = wanted.tuning.isNormal() == (current == nullptr);
    if (isSameKind && current == nullptr && !direct.canJump()) {
        return;
    }
    const std::int64_t seekPosition = requested.exchange(nothing, std::memory_order_relaxed);
    settings = wanted;
    if (seekPosition != nothing && !isDecoded(seekPosition, 0)) {
        startPosition = seekPosition; // Goes silent until it is.
        return;
    }
    if (!isSameKind) {
        changeOver(seekPosition);
    } else if (current == nullptr) {
        direct.setLoop(settings.loop);
        if (seekPosition != nothing) {
            direct.jumpTo(seekPosition);
        }
    } else {
        current->setTuning(settings.tuning);
        if (seekPosition != nothing || !current->setLoop(settings.loop)) {
            changeOver(seekPosition);
        }
    }
}

void TrackPlayback::changeOver(std::int64_t seekPosition) noexcept {
    framesToWait = 0;
    other = nullptr;
    if (!settings.tuning.isNormal()) {
        other = current == stretched.data() ? &stretched[1] : stretched.data();
        const int perStep = workAhead * stepLength;
        const int numSteps = (other->delay() + perStep - 1) / perStep;
        framesToWait = numSteps * stepLength;
    }
    start(other, seekPosition == nothing ? heardAfter(framesToWait) : seekPosition);
    isWaiting = true;
}

void TrackPlayback::start(Source source, std::int64_t position) noexcept {
    const std::int64_t place = insideLoop(position);
    if (source == nullptr) {
        direct.setLoop(settings.loop);
        direct.restartAt(place);
    } else {
        source->start(place, settings.loop, settings.tuning);
    }
}

std::int64_t TrackPlayback::insideLoop(std::int64_t position) const noexcept {
    const auto& loop = settings.loop;
    if (!direct.canRepeat(loop) || position < loop.end) {
        return position;
    }
    // Just past the end, the beat goes on. From further away, the loop starts anew.
    const std::int64_t repeated = position - (loop.end - loop.start);
    const bool isJustPast = position - loop.end < sound->sampleRate() / 10;
    return isJustPast && repeated < loop.end ? repeated : loop.start;
}

std::int64_t TrackPlayback::heardAfter(int numFrames) const noexcept {
    return current == nullptr ? direct.position() + numFrames : current->positionAfter(numFrames);
}

std::int64_t TrackPlayback::reached() const noexcept {
    if (startPosition != nothing) {
        return startPosition;
    }
    if (isWaiting) {
        return other == nullptr ? direct.position() : other->positionAfter(0);
    }
    return heardAfter(0);
}

bool TrackPlayback::isDecoded(std::int64_t position, int numSamples) const noexcept {
    if (sound->isFinished()) {
        return true;
    }
    const double seconds = reserveSeconds + static_cast<double>(numSamples) / outputRate;
    const auto needed = static_cast<std::int64_t>(seconds * sound->sampleRate());
    return position + needed < sound->numReady();
}

bool TrackPlayback::canPlay(int numSamples) const noexcept {
    return startPosition == nothing && isDecoded(heardAfter(0), numSamples) &&
           (current == nullptr || current->framesUntilReady() == 0);
}

BackingTrack::Frame TrackPlayback::read(Source source) noexcept {
    return source == nullptr ? direct.next() : source->next();
}

BackingTrack::Frame TrackPlayback::nextAtFileRate() noexcept {
    if (isWaiting) {
        if (framesToWait == 0) {
            isWaiting = false;
            std::swap(current, other);
            fadeLeft = fadeLength;
        } else if (framesToWait-- % stepLength == 0) {
            other->prepareAhead(workAhead * stepLength);
        }
    }
    const auto frame = read(current);
    if (fadeLeft == 0) {
        return frame;
    }
    const float share = static_cast<float>(fadeLeft--) / static_cast<float>(fadeLength);
    return blend(frame, read(other), share);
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
    if (!sound->isFinished() || startPosition != nothing || isChangingOver()) {
        return false;
    }
    // The converter still holds the last samples when the reader has reached the end.
    const auto ringing =
        current == nullptr ? 0 : static_cast<std::int64_t>(ringingSeconds * sound->sampleRate());
    return heardAfter(0) > sound->length() + ringing + std::int64_t{2} * converters[0].lookAhead();
}

void TrackPlayback::publishPosition() noexcept {
    published.store(
        std::clamp(reached(), std::int64_t{0}, sound->length()), std::memory_order_relaxed
    );
}

} // namespace valtor::standalone
