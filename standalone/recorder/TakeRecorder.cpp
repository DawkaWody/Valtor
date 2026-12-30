#include "standalone/recorder/TakeRecorder.h"

#include <algorithm>
#include <array>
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

TakeRecorder::TakeRecorder(Options recorderOptions)
    : Thread("Valtor recorder")
    , options(std::move(recorderOptions))
    , dryFifo(1, fifoCapacity)
    , wetFifo(TakeWriter::numWetChannels, fifoCapacity)
    , chunk(1 + TakeWriter::numWetChannels, chunkSize) {
    startThread();
}

TakeRecorder::~TakeRecorder() {
    end(EndReason::audioStopped);
    signalThreadShouldExit();
    notify();
    stopThread(shutdownMs);
}

void TakeRecorder::start(RecordingFiles files, int rigLatencySamples) {
    if (isRecording()) {
        return;
    }
    destination = std::move(files);
    latency = std::max(0, rigLatencySamples);
    recordingRate = deviceRate.load();
    dryFifo.reset();
    wetFifo.reset();
    wetSamplesToSkip = latency;
    numDry = 0;
    numWet = 0;
    samplesRecorded = 0;
    reason = noReasonYet;
    stage.store(Stage::opening, std::memory_order_release);
    notify();
}

void TakeRecorder::stop() {
    // While the files are still being opened, the recording ends without a sound.
    auto expected = Stage::recording;
    if (!stage.compare_exchange_strong(expected, Stage::stopping) && expected == Stage::opening) {
        end(EndReason::stopped);
    }
}

void TakeRecorder::finishWithoutAudio() {
    end(EndReason::audioStopped);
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
    const auto now = stage.load();
    return now == Stage::opening || now == Stage::recording || now == Stage::stopping;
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

void TakeRecorder::prepare(double newSampleRate, int /*maximumBlockSize*/) {
    // The files can't continue at another rate, and there is a gap in any case.
    end(EndReason::audioStopped);
    deviceRate = newSampleRate;
    isBlockRecorded = false;
}

void TakeRecorder::beforeRig(std::span<float> guitar) noexcept {
    inputPeak.push(guitar);
    lastHeardMs.store(juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    hasHeard.store(true, std::memory_order_relaxed);

    const auto now = stage.load(std::memory_order_acquire);
    isBlockRecorded = now == Stage::recording || now == Stage::stopping;
    if (now != Stage::recording) {
        return;
    }
    const std::array<const float*, 1> channels{guitar.data()};
    const int numSamples = static_cast<int>(guitar.size());
    if (dryFifo.push(channels.data(), numSamples)) {
        numDry += numSamples;
        samplesRecorded.store(numDry, std::memory_order_relaxed);
    } else {
        isBlockRecorded = false;
        end(EndReason::diskTooSlow);
    }
}

void TakeRecorder::afterRig(engine::AudioBlock output) noexcept {
    if (!isBlockRecorded) {
        return;
    }
    if (output.numChannels() == 0) {
        end(EndReason::audioStopped);
        return;
    }
    // The start of the guitar arrives late by the delay of the rig, and so does its end.
    const int skipped = std::min(wetSamplesToSkip, output.numSamples());
    wetSamplesToSkip -= skipped;
    const auto missing = numDry - numWet;
    const int numSamples =
        static_cast<int>(std::min<juce::int64>(output.numSamples() - skipped, missing));
    const auto left = output.channel(0);
    const auto right = output.channel(output.numChannels() > 1 ? 1 : 0);
    const std::array<const float*, TakeWriter::numWetChannels> channels{
        left.data() + skipped, right.data() + skipped
    };
    if (!wetFifo.push(channels.data(), numSamples)) {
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

void TakeRecorder::record() {
    juce::int64 length = 0;
    {
        TakeWriter writer{destination, recordingRate, options.freeSpace};
        auto expected = Stage::opening;
        stage.compare_exchange_strong(expected, Stage::recording, std::memory_order_acq_rel);
        lastHeardMs = juce::Time::getMillisecondCounter();
        while (isActive()) {
            writeReadySamples(writer);
            if (writer.status() == TakeWriter::Status::diskFull) {
                end(EndReason::diskFull);
            } else if (writer.status() == TakeWriter::Status::failed) {
                end(EndReason::writingFailed);
            } else if (
                juce::Time::getMillisecondCounter() - lastHeardMs.load() > options.patienceMs
            ) {
                end(EndReason::audioStopped);
            }
            wait(diskIntervalMs);
        }
        writeReadySamples(writer);
        writer.secure();
        length = writer.numSamples();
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
