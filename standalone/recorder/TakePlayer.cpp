#include "standalone/recorder/TakePlayer.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr double fadeSeconds = 0.01;
constexpr int fifoCapacity = 131072;
/// Long enough for a slow disk, and short enough to end a loop soon.
constexpr double secondsAhead = 0.5;
constexpr int diskIntervalMs = 10;
/// Without a block for so long, no audio is running.
constexpr juce::uint32 patienceMs = 500;
constexpr int shutdownMs = 10000;

} // namespace

TakePlayer::TakePlayer()
    : Thread("Valtor take player")
    , fifo(TakeReader::numChannels, fifoCapacity)
    , chunk(TakeReader::numChannels, TakeReader::maximumBlockSize)
    , mixBefore(0.0F, fadeSeconds)
    , mixAfter(0.0F, fadeSeconds) {
    startThread();
}

TakePlayer::~TakePlayer() {
    signalThreadShouldExit();
    notify();
    stopThread(shutdownMs);
}

void TakePlayer::play(const juce::File& file, Mode mode) {
    {
        const juce::ScopedLock lock{requestLock};
        pending = Request{.file = file, .mode = mode};
        isWanted = true;
        playing = true;
    }
    notify();
}

void TakePlayer::stop() {
    {
        const juce::ScopedLock lock{requestLock};
        pending.reset();
        isWanted = false;
        requestStop();
    }
    notify();
}

void TakePlayer::stopAndClose() {
    stop();
    while (isPlaying() || isFileOpen.load()) {
        sleep(1);
    }
}

void TakePlayer::requestStop() {
    auto expected = Stage::playing;
    stage.compare_exchange_strong(expected, Stage::stopping);
}

void TakePlayer::setLooping(bool shouldLoop) {
    looping = shouldLoop;
}

double TakePlayer::positionSeconds() const {
    const double rate = deviceRate.load();
    const double length = lengthSeconds.load();
    if (rate <= 0.0 || length <= 0.0 || stage.load() == Stage::idle) {
        return 0.0;
    }
    return std::fmod(static_cast<double>(samplesPlayed.load()) / rate, length);
}

void TakePlayer::prepare(double newSampleRate, int maximumBlockSize) {
    const juce::ScopedLock lock{requestLock};
    // What was read for the old device doesn't fit the new one.
    stage = Stage::idle;
    deviceRate = newSampleRate;
    block.setSize(TakeReader::numChannels, maximumBlockSize);
    for (auto* mix : {&mixBefore, &mixAfter}) {
        mix->prepare(newSampleRate);
    }
    silence();
}

void TakePlayer::silence() noexcept {
    isActive = false;
    for (auto* mix : {&mixBefore, &mixAfter}) {
        mix->setTarget(0.0F);
        mix->reset();
    }
}

void TakePlayer::beforeRig(std::span<float> guitar) noexcept {
    lastBlockMs.store(juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    const auto now = stage.load(std::memory_order_acquire);
    if (now == Stage::idle) {
        if (isActive) {
            silence(); // The disk thread gave up waiting for a block.
        }
        return;
    }
    if (!isActive) {
        isActive = true;
        mixBefore.setTarget(1.0F);
        mixAfter.setTarget(1.0F);
    }
    // Looked at first, because the disk thread sets it after the last samples.
    const bool hasEnd = isAllRead.load(std::memory_order_acquire);
    const int numSamples = static_cast<int>(guitar.size());
    const int numRead = fifo.pop(block.getArrayOfWritePointers(), numSamples);
    for (int channel = 0; channel < block.getNumChannels(); ++channel) {
        std::fill_n(block.getWritePointer(channel) + numRead, numSamples - numRead, 0.0F);
    }
    samplesPlayed.fetch_add(numRead, std::memory_order_relaxed);
    if (now == Stage::stopping || (hasEnd && numRead < numSamples)) {
        mixBefore.setTarget(0.0F);
        mixAfter.setTarget(0.0F);
    }

    const bool isDry = playedMode.load(std::memory_order_relaxed) == Mode::throughRig;
    const float* take = block.getReadPointer(0);
    for (std::size_t i = 0; i < guitar.size(); ++i) {
        const float mix = mixBefore.next();
        guitar[i] = guitar[i] * (1.0F - mix) + (isDry ? take[i] * mix : 0.0F);
    }
}

void TakePlayer::afterRig(engine::AudioBlock output) noexcept {
    if (!isActive) {
        return;
    }
    const bool isWet = playedMode.load(std::memory_order_relaxed) == Mode::asRecorded;
    for (int i = 0; i < output.numSamples(); ++i) {
        const float mix = mixAfter.next();
        for (int channel = 0; channel < output.numChannels() && isWet; ++channel) {
            const int source = std::min(channel, block.getNumChannels() - 1);
            output.channel(channel)[static_cast<std::size_t>(i)] +=
                mix * block.getReadPointer(source)[i];
        }
    }
    if (mixAfter.value() <= 0.0F && !mixAfter.isRamping()) {
        isActive = false;
        stage.store(Stage::idle, std::memory_order_release);
    }
}

void TakePlayer::run() {
    while (!threadShouldExit()) {
        std::optional<Request> request;
        {
            const juce::ScopedLock lock{requestLock};
            request = std::exchange(pending, std::nullopt);
            if (request) {
                requestStop();
            }
        }
        if (request) {
            waitUntilSilent();
            open(*request);
        }
        if (stage.load() == Stage::stopping) {
            waitUntilSilent();
        } else if (stage.load() == Stage::playing) {
            fill();
        }
        {
            const juce::ScopedLock lock{requestLock};
            if (stage.load() == Stage::idle) {
                reader.reset();
                isFileOpen = false;
                playing = pending.has_value();
            }
        }
        wait(playing ? diskIntervalMs : -1);
    }
}

void TakePlayer::waitUntilSilent() {
    while (stage.load(std::memory_order_acquire) != Stage::idle && !threadShouldExit()) {
        if (juce::Time::getMillisecondCounter() - lastBlockMs.load() > patienceMs) {
            const juce::ScopedLock lock{requestLock};
            stage = Stage::idle; // Nobody is left to fade out.
            return;
        }
        sleep(1);
    }
}

void TakePlayer::open(const Request& request) {
    const double rate = deviceRate.load();
    isFileOpen = true;
    auto file = openSoundFile(request.file);
    if (file == nullptr || rate <= 0.0) {
        hasFailed = true;
        return;
    }
    lengthSeconds = static_cast<double>(file->lengthInSamples) / file->sampleRate;
    reader = std::make_unique<TakeReader>(std::move(file), rate);
    fifo.reset();
    samplesPlayed = 0;
    isAllRead = false;
    playedMode = request.mode;
    fill();

    const juce::ScopedLock lock{requestLock};
    // Stopped or started again in the meantime, or the device has changed.
    if (isWanted && !pending && juce::exactlyEqual(rate, deviceRate.load())) {
        stage.store(Stage::playing, std::memory_order_release);
    }
}

void TakePlayer::fill() {
    const bool shouldLoop = looping.load();
    if (isAllRead.load() && !shouldLoop) {
        return;
    }
    isAllRead = false;
    const int wanted = std::min(
        juce::roundToInt(secondsAhead * deviceRate.load()), fifoCapacity - chunk.getNumSamples() - 1
    );
    while (fifo.numReady() < wanted) {
        const int numRead =
            reader->read(chunk.getArrayOfWritePointers(), chunk.getNumSamples(), shouldLoop);
        if (!fifo.push(chunk.getArrayOfReadPointers(), numRead)) {
            return;
        }
        if (numRead < chunk.getNumSamples()) {
            isAllRead.store(true, std::memory_order_release);
            return;
        }
    }
}

} // namespace valtor::standalone
