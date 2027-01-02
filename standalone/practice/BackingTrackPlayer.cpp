#include "standalone/practice/BackingTrackPlayer.h"

#include "engine/dsp/Decibels.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace valtor::standalone {

namespace {

/// Shorter sections would sound like a buzz.
constexpr double minimumLoopSeconds = 0.1;

TrackTuning clamped(TrackTuning tuning) {
    return {
        .speedPercent =
            std::clamp(tuning.speedPercent, TrackTuning::lowestSpeed, TrackTuning::highestSpeed),
        .semitones =
            std::clamp(tuning.semitones, -TrackTuning::largestShift, TrackTuning::largestShift),
    };
}

double secondsIn(std::int64_t frames, int sampleRate) {
    return static_cast<double>(frames) / sampleRate;
}

void add(engine::AudioBlock output, int index, BackingTrack::Frame frame) noexcept {
    const auto i = static_cast<std::size_t>(index);
    if (output.numChannels() == 1) {
        output.channel(0)[i] += 0.5F * (frame[0] + frame[1]);
    } else if (output.numChannels() > 1) {
        output.channel(0)[i] += frame[0];
        output.channel(1)[i] += frame[1];
    }
}

} // namespace

BackingTrackPlayer::BackingTrackPlayer()
    : volume(engine::decibelsToGain(BackingTrackState::defaultVolumeDb))
    , gain(volume)
    , thread([this] { readFiles(); }) {}

BackingTrackPlayer::~BackingTrackPlayer() {
    {
        const std::scoped_lock lock{mutex};
        isClosing = true;
    }
    wake.notify_one();
    thread.join();
    delete pending.load();
    delete retired.load();
    delete active;
}

void BackingTrackPlayer::open(const juce::File& file) {
    requestFile({.file = file});
}

void BackingTrackPlayer::restore(const BackingTrackState& newState) {
    setVolume(newState.volumeDb);
    BackingTrackState wanted;
    {
        const std::scoped_lock lock{mutex};
        const float volumeDb = current.volumeDb;
        current = newState;
        current.volumeDb = volumeDb;
        current.tuning = clamped(newState.tuning);
        wanted = current;
        latest = nullptr;
        delete pending.exchange(nullptr);
    }
    requestFile(wanted);
}

void BackingTrackPlayer::requestFile(const BackingTrackState& wanted) {
    playing = false;
    {
        const std::scoped_lock lock{mutex};
        request = wanted;
        openingFile = wanted.file;
        problem = TrackProblem::none;
    }
    wake.notify_one();
}

void BackingTrackPlayer::readFiles() {
    std::unique_ptr<Reading> reading;
    while (true) {
        std::optional<BackingTrackState> wanted;
        {
            std::unique_lock lock{mutex};
            wake.wait(lock, [&] { return isClosing || request || reading != nullptr; });
            if (isClosing) {
                return;
            }
            wanted = std::exchange(request, std::nullopt);
        }
        if (wanted) {
            openRequested(*wanted, reading);
        } else if (!readNext(*reading)) {
            reading.reset();
        }
    }
}

void BackingTrackPlayer::openRequested(
    const BackingTrackState& wanted, std::unique_ptr<Reading>& reading
) {
    if (wanted.file == juce::File{}) {
        reading.reset();
        return;
    }
    auto next = std::make_unique<Reading>();
    next->file = wanted.file;
    auto found = next->decoder.open(wanted.file);
    if (found == TrackProblem::none) {
        next->track = std::make_shared<BackingTrack>(
            next->decoder.sampleRate(), next->decoder.expectedLength()
        );
        // Some damaged files only fail here.
        static_cast<void>(next->decoder.decodeNext(*next->track));
        if (next->track->numReady() > 0) {
            if (install(*next, wanted)) {
                reading = std::move(next);
            }
            return;
        }
        found = next->decoder.problem();
    }
    const std::scoped_lock lock{mutex};
    if (!request) {
        problem = found;
        problemFile = wanted.file;
        openingFile = juce::File{};
    }
}

bool BackingTrackPlayer::readNext(Reading& reading) {
    if (!reading.track->isFinished() && reading.decoder.decodeNext(*reading.track)) {
        return true;
    }
    const auto found = reading.decoder.problem();
    const std::scoped_lock lock{mutex};
    if (found != TrackProblem::none && !request) {
        problem = found;
        problemFile = reading.file;
    }
    return false;
}

bool BackingTrackPlayer::install(const Reading& reading, const BackingTrackState& wanted) {
    auto playback = std::make_unique<TrackPlayback>(reading.track);
    const std::scoped_lock lock{mutex};
    if (request) {
        return false; // The user has chosen something else by now.
    }
    if (deviceRate > 0) {
        playback->prepare(deviceRate);
    }
    latest = playback.get();
    const float volumeDb = current.volumeDb;
    current = wanted;
    current.volumeDb = volumeDb;
    openingFile = juce::File{};
    applyLoop();
    latest->setTuning(current.tuning);
    latest->seek(toFrames(wanted.positionSeconds));
    playing = false;
    delete pending.exchange(playback.release());
    return true;
}

BackingTrackPlayer::Status BackingTrackPlayer::status() {
    delete retired.exchange(nullptr);
    const std::scoped_lock lock{mutex};
    Status result{.opening = openingFile, .problem = problem, .problemFile = problemFile};
    if (latest != nullptr) {
        const auto& track = latest->track();
        result.file = current.file;
        result.lengthSeconds = lengthSeconds();
        if (!track.isFinished()) {
            const double share =
                static_cast<double>(track.numReady()) / static_cast<double>(track.length());
            result.loadedShare = std::min(share, 1.0);
        }
    }
    return result;
}

void BackingTrackPlayer::setPlaying(bool shouldPlay) {
    const std::scoped_lock lock{mutex};
    playing = shouldPlay && latest != nullptr;
}

void BackingTrackPlayer::seek(double seconds) {
    const std::scoped_lock lock{mutex};
    if (latest != nullptr) {
        latest->seek(toFrames(seconds));
    }
}

void BackingTrackPlayer::setLoopStart(double seconds) {
    const std::scoped_lock lock{mutex};
    const double latestStart = std::max(0.0, lengthSeconds() - minimumLoopSeconds);
    current.loopStartSeconds = std::clamp(seconds, 0.0, latestStart);
    if (current.loopEndSeconds &&
        *current.loopEndSeconds < current.loopStartSeconds + minimumLoopSeconds) {
        current.loopEndSeconds.reset();
    }
    applyLoop();
}

void BackingTrackPlayer::setLoopEnd(double seconds) {
    const std::scoped_lock lock{mutex};
    if (seconds >= lengthSeconds()) {
        current.loopEndSeconds.reset();
    } else {
        current.loopEndSeconds = std::max(seconds, minimumLoopSeconds);
        if (current.loopStartSeconds > *current.loopEndSeconds - minimumLoopSeconds) {
            current.loopStartSeconds = 0.0;
        }
    }
    applyLoop();
}

void BackingTrackPlayer::setLooping(bool shouldLoop) {
    const std::scoped_lock lock{mutex};
    current.isLooping = shouldLoop;
    applyLoop();
}

void BackingTrackPlayer::setVolume(float volumeDb) {
    const std::scoped_lock lock{mutex};
    current.volumeDb = std::clamp(volumeDb, lowestVolumeDb, highestVolumeDb);
    volume = engine::decibelsToGain(current.volumeDb);
}

void BackingTrackPlayer::setTuning(TrackTuning tuning) {
    const std::scoped_lock lock{mutex};
    current.tuning = clamped(tuning);
    if (latest != nullptr) {
        latest->setTuning(current.tuning);
    }
}

BackingTrackState BackingTrackPlayer::state() const {
    const std::scoped_lock lock{mutex};
    auto result = current;
    if (latest != nullptr) {
        result.positionSeconds = secondsIn(latest->position(), latest->track().sampleRate());
    }
    return result;
}

void BackingTrackPlayer::applyLoop() {
    if (latest == nullptr) {
        return;
    }
    TrackLoop loop;
    if (current.isLooping) {
        loop.start = toFrames(current.loopStartSeconds);
        loop.end =
            current.loopEndSeconds ? toFrames(*current.loopEndSeconds) : TrackPlayback::trackEnd;
    }
    latest->setLoop(loop);
}

double BackingTrackPlayer::lengthSeconds() const {
    return latest == nullptr ? 0.0
                             : secondsIn(latest->track().length(), latest->track().sampleRate());
}

std::int64_t BackingTrackPlayer::toFrames(double seconds) const {
    // Sessions are files, which can hold anything.
    const double inTrack = std::isfinite(seconds) ? std::clamp(seconds, 0.0, lengthSeconds()) : 0.0;
    return std::llround(inTrack * latest->track().sampleRate());
}

void BackingTrackPlayer::prepare(double sampleRate, int /*maximumBlockSize*/) {
    const std::scoped_lock lock{mutex};
    deviceRate = juce::roundToInt(sampleRate);
    // The audio thread is stopped, so its objects may be touched.
    if (auto* newest = pending.exchange(nullptr)) {
        delete active;
        active = newest;
    }
    if (active != nullptr) {
        active->prepare(deviceRate);
    }
    gate = engine::SmoothedValue{0.0F, fadeSeconds};
    gate.prepare(sampleRate);
    gain.prepare(sampleRate);
}

void BackingTrackPlayer::switchToPendingTrack() noexcept {
    if (retired.load(std::memory_order_acquire) != nullptr) {
        return; // Another thread still has to delete the track before.
    }
    if (auto* newest = pending.exchange(nullptr, std::memory_order_acq_rel)) {
        retired.store(active, std::memory_order_release);
        active = newest;
    }
}

void BackingTrackPlayer::afterRig(engine::AudioBlock output) noexcept {
    blockCount.fetch_add(1, std::memory_order_relaxed);
    const auto isOpen = [this] { return gate.isRamping() || gate.value() > 0.0F; };
    if (!isOpen()) {
        switchToPendingTrack();
    }
    if (active == nullptr) {
        return;
    }

    active->update(isOpen(), output.numSamples());
    const bool shouldSound = playing && pending.load(std::memory_order_relaxed) == nullptr &&
                             active->canPlay(output.numSamples());
    gate.setTarget(shouldSound ? 1.0F : 0.0F);
    gain.setTarget(volume);
    for (int i = 0; i < output.numSamples() && isOpen(); ++i) {
        const float level = gate.next() * gain.next();
        const auto frame = active->next();
        add(output, i, {level * frame[0], level * frame[1]});
    }
    active->publishPosition();

    if (playing && active->isAtEnd()) {
        // Everything after the end is silence, so closing at once can't click.
        playing = false;
        gate.setTarget(0.0F);
        gate.reset();
        active->seek(0);
    }
}

} // namespace valtor::standalone
