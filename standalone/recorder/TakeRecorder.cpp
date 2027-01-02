#include "standalone/recorder/TakeRecorder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <utility>

namespace valtor::standalone {

namespace {

/// Over 10 seconds at 48 kHz, for disks that take a break.
constexpr int fifoCapacity = 524288;
constexpr int chunkSize = 8192;
constexpr int diskIntervalMs = 20;
constexpr juce::uint32 hearingMs = 500;
constexpr int shutdownMs = 10000;

} // namespace

TakeRecorder::TakeRecorder(Metronome& metronome, Options recorderOptions)
    : Thread("Valtor recorder")
    , options(std::move(recorderOptions))
    , dryFifo(1, fifoCapacity)
    , wetFifo(TakeWriter::numWetChannels, fifoCapacity)
    , cue(metronome)
    , chunk(1 + TakeWriter::numWetChannels, chunkSize) {
    startThread();
}

TakeRecorder::~TakeRecorder() {
    end(EndReason::audioStopped);
    signalThreadShouldExit();
    notify();
    stopThread(shutdownMs);
}

void TakeRecorder::start(int rigLatencySamples) {
    if (isRecording()) {
        return;
    }
    setRigLatency(rigLatencySamples);
    recordingRate = deviceRate.load();
    dryFifo.reset();
    wetFifo.reset();
    hasBegun = false;
    numDry = 0;
    numWet = 0;
    samplesRecorded = 0;
    place = Place::unknown;
    reason = noReasonYet;
    lastHeardMs = juce::Time::getMillisecondCounter();
    stage.store(Stage::waiting, std::memory_order_release);
    notify();
}

bool TakeRecorder::needsFiles() const {
    return isRecording() && samplesRecorded.load() > 0 && place.load() == Place::unknown;
}

void TakeRecorder::provideFiles(std::optional<RecordingFiles> files) {
    if (!needsFiles()) {
        return;
    }
    if (files) {
        destination = std::move(*files);
        place.store(Place::known, std::memory_order_release);
    } else {
        end(EndReason::writingFailed);
        place.store(Place::missing, std::memory_order_release);
    }
    notify();
}

void TakeRecorder::stop() {
    for (auto now = stage.load(); now == Stage::waiting || now == Stage::recording;) {
        if (stage.compare_exchange_weak(now, Stage::stopping)) {
            return;
        }
    }
}

void TakeRecorder::finishWithoutAudio() {
    end(EndReason::audioStopped);
    provideFiles(std::nullopt);
    while (isRecording()) {
        notify();
        sleep(1);
    }
}

std::optional<TakeRecorder::Result> TakeRecorder::takeResult() {
    const juce::ScopedLock lock{resultLock};
    return std::exchange(result, std::nullopt);
}

double TakeRecorder::seconds() const {
    const double rate = recordingRate;
    return rate > 0.0 ? static_cast<double>(samplesRecorded.load()) / rate : 0.0;
}

bool TakeRecorder::isHearing() const {
    return hasHeard && juce::Time::getMillisecondCounter() - lastHeardMs.load() < hearingMs;
}

bool TakeRecorder::isActive() const {
    const auto now = stage.load(std::memory_order_acquire);
    return now == Stage::waiting || now == Stage::recording || now == Stage::stopping;
}

void TakeRecorder::end(EndReason why) noexcept {
    if (stage.load() == Stage::idle) {
        return;
    }
    // The first reason counts, and it is there before the disk thread looks at it.
    auto noReason = noReasonYet;
    if (reason.compare_exchange_strong(noReason, static_cast<int>(why))) {
        stage.store(Stage::ended, std::memory_order_release);
    }
}

void TakeRecorder::prepare(double newSampleRate, int maximumBlockSize) {
    // The files can't continue at another rate, and there is a gap in any case.
    end(EndReason::audioStopped);
    deviceRate = newSampleRate;
    isBlockRecorded = false;
    cue.prepare(newSampleRate);
    lookBack = static_cast<int>(std::ceil(StartCue::maximumLookBackSeconds * newSampleRate));
    const int longestStart = maximumBlockSize + lookBack;
    recentDry.prepare(longestStart);
    recentWet.prepare(longestStart);
    startSound.setSize(TakeWriter::numWetChannels, longestStart);
}

void TakeRecorder::beforeRig(std::span<float> guitar) noexcept {
    inputPeak.push(guitar);
    lastHeardMs.store(juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    hasHeard.store(true, std::memory_order_relaxed);
    const int numSamples = static_cast<int>(guitar.size());
    const std::array<float*, 1> channel{guitar.data()};
    recentDry.push({channel.data(), 1, numSamples});

    const auto now = stage.load(std::memory_order_acquire);
    if (now != Stage::waiting) {
        cue.cancel();
    } else if (!cue.isArmed()) {
        cue.arm();
    }
    const auto start = cue.findStart(guitar);

    isBlockRecorded = false;
    if (start) {
        beginRecording(*start, numSamples);
    } else if (now == Stage::recording) {
        isBlockRecorded = true;
        pushDry(guitar.data(), numSamples);
    } else if (now == Stage::stopping) {
        isBlockRecorded = hasBegun;
        if (!hasBegun) {
            end(EndReason::stopped);
        }
    }
}

void TakeRecorder::beginRecording(int start, int numSamples) noexcept {
    auto expected = Stage::waiting;
    if (!stage.compare_exchange_strong(expected, Stage::recording)) {
        return; // Cancelled just now. The next block ends it.
    }
    const int first = std::max(start, -lookBack);
    wetStart = first + latency.load();
    hasBegun = true;
    isBlockRecorded = true;
    collect(recentDry, numSamples - first);
    pushDry(startSound.getReadPointer(0), numSamples - first);
}

void TakeRecorder::collect(const RecentAudio& recent, int numFrames) noexcept {
    float* left = startSound.getWritePointer(0);
    float* right = startSound.getWritePointer(1);
    for (int i = 0; i < numFrames; ++i) {
        const auto frame = recent.framesAgo(numFrames - i);
        left[i] = frame[0];
        right[i] = frame[1];
    }
}

void TakeRecorder::pushDry(const float* samples, int numSamples) noexcept {
    if (dryFifo.push(&samples, numSamples)) {
        numDry += numSamples;
        samplesRecorded.store(numDry, std::memory_order_relaxed);
    } else {
        isBlockRecorded = false;
        end(EndReason::diskTooSlow);
    }
}

void TakeRecorder::afterRig(engine::AudioBlock output) noexcept {
    recentWet.push(output);
    if (!isBlockRecorded) {
        return;
    }
    if (output.numChannels() == 0) {
        end(EndReason::audioStopped);
        return;
    }
    // The start of the guitar arrives late by the delay of the rig, and so does its end.
    if (wetStart >= output.numSamples()) {
        wetStart -= output.numSamples();
        return;
    }
    const int numNew = output.numSamples() - std::exchange(wetStart, 0);
    collect(recentWet, numNew);
    const int numSamples = static_cast<int>(std::min<juce::int64>(numNew, numDry - numWet));
    if (!wetFifo.push(startSound.getArrayOfReadPointers(), numSamples)) {
        end(EndReason::diskTooSlow);
        return;
    }
    numWet += numSamples;
    if (numWet == numDry && stage.load(std::memory_order_acquire) == Stage::stopping) {
        end(EndReason::stopped);
    }
}

void TakeRecorder::run() {
    while (true) {
        if (stage.load(std::memory_order_acquire) != Stage::idle) {
            record();
        }
        if (threadShouldExit()) {
            return;
        }
        wait(-1);
    }
}

bool TakeRecorder::isFinished() const {
    // Sound that was recorded already waits for its files.
    return !isActive() &&
           (place.load() != Place::unknown || samplesRecorded.load() == 0 || threadShouldExit());
}

void TakeRecorder::record() {
    std::unique_ptr<TakeWriter> writer;
    for (bool isLast = false; !isLast;) {
        isLast = isFinished(); // Asked first, so that the last samples are written.
        if (writer == nullptr && place.load(std::memory_order_acquire) == Place::known) {
            writer = std::make_unique<TakeWriter>(destination, recordingRate, options.freeSpace);
        }
        if (writer != nullptr) {
            writeReadySamples(*writer);
            if (writer->status() == TakeWriter::Status::diskFull) {
                end(EndReason::diskFull);
            } else if (writer->status() == TakeWriter::Status::failed) {
                end(EndReason::writingFailed);
            }
        }
        const auto heardMs = lastHeardMs.load();
        if (static_cast<int>(juce::Time::getMillisecondCounter() - heardMs) > options.patienceMs) {
            end(EndReason::audioStopped);
        }
        if (!isLast) {
            wait(diskIntervalMs);
        }
    }
    juce::int64 length = 0;
    if (writer != nullptr) {
        writer->secure();
        length = writer->numSamples();
        writer.reset();
    }
    {
        const juce::ScopedLock lock{resultLock};
        const double seconds =
            recordingRate > 0.0 ? static_cast<double>(length) / recordingRate : 0.0;
        result = Result{.reason = static_cast<EndReason>(reason.load()), .seconds = seconds};
    }
    stage.store(Stage::idle, std::memory_order_release);
}

void TakeRecorder::writeReadySamples(TakeWriter& writer) {
    // Always the same length of both, so that they match whenever the recording ends.
    while (writer.status() == TakeWriter::Status::good) {
        const int ready = std::min({dryFifo.numReady(), wetFifo.numReady(), chunkSize});
        if (ready == 0) {
            return;
        }
        auto* const* channels = chunk.getArrayOfWritePointers();
        const int numDryRead = dryFifo.pop(channels, ready);
        const int numWetRead = wetFifo.pop(channels + 1, ready);
        jassert(numDryRead == ready && numWetRead == ready);
        writer.write(channels[0], channels + 1, std::min(numDryRead, numWetRead));
    }
}

} // namespace valtor::standalone
