#include "standalone/practice/Looper.h"

#include "engine/dsp/Decibels.h"

#include <algorithm>
#include <cmath>

namespace valtor::standalone {

namespace {

constexpr double loopEndFadeSeconds = 0.01;
constexpr double undoFadeSeconds = 0.01;

} // namespace

void Looper::setVolumeDb(float volumeDb) noexcept {
    volume = volumeDb <= minimumVolumeDb
                 ? 0.0F
                 : engine::decibelsToGain(std::min(volumeDb, maximumVolumeDb));
}

void Looper::prepare(double newSampleRate, int maximumBlockSize) {
    if (newSampleRate != sampleRate) {
        sampleRate = newSampleRate;
        memory.prepare(static_cast<int>(maximumSeconds * sampleRate));
        memory.begin();
        current = LooperState::empty;
        wasCleared = false;
    }
    const auto fadeLength = static_cast<int>(std::ceil(loopEndFadeSeconds * sampleRate));
    const auto lookBack =
        static_cast<int>(std::ceil(StartCue::maximumLookBackSeconds * sampleRate));
    beforeStart.assign(static_cast<std::size_t>(fadeLength), StereoFrame{});
    recent.prepare(maximumBlockSize + lookBack + fadeLength);
    cue.prepare(sampleRate);
    recordingStart.reset();

    if (current == LooperState::recording || current == LooperState::waiting) {
        current = LooperState::empty;
    } else if (current != LooperState::empty) {
        current = LooperState::stopped;
    }
    position = 0;
    undoFadeLength = std::max(1, static_cast<int>(undoFadeSeconds * sampleRate));
    undoFadeLeft = 0;
    volumeGain.setTarget(volume);
    volumeGain.prepare(sampleRate);
    playGain.setTarget(0.0F);
    playGain.prepare(sampleRate);
    overdubGain.setTarget(0.0F);
    overdubGain.prepare(sampleRate);
    show();
}

void Looper::beforeRig(std::span<float> guitar) noexcept {
    handleCommand();
    recordingStart = cue.findStart(guitar);
}

void Looper::handleCommand() noexcept {
    const auto command = commands.front();
    if (!command || isFading()) {
        return;
    }
    if (command == Command::next && current == LooperState::playing &&
        !memory.canStartLayer(position)) {
        return; // Possible in a moment.
    }
    commands.pop();
    switch (*command) {
    case Command::next:
        goToNext();
        break;
    case Command::stopOrPlay:
        stopOrPlay();
        break;
    case Command::undo:
        undo();
        break;
    case Command::clear:
        clear();
        break;
    }
}

void Looper::goToNext() noexcept {
    switch (current) {
    case LooperState::empty:
        cue.arm();
        current = LooperState::waiting;
        break;
    case LooperState::waiting:
        cue.cancel();
        current = LooperState::empty;
        break;
    case LooperState::recording:
        requestEnd(false);
        break;
    case LooperState::playing:
        memory.startLayer(position);
        overdubGain.setTarget(1.0F);
        current = LooperState::overdubbing;
        break;
    case LooperState::overdubbing:
        overdubGain.setTarget(0.0F);
        current = LooperState::playing;
        break;
    case LooperState::stopped:
        startPlaying(0);
        break;
    }
}

void Looper::stopOrPlay() noexcept {
    switch (current) {
    case LooperState::empty:
        break;
    case LooperState::waiting:
        cue.cancel();
        current = LooperState::empty;
        break;
    case LooperState::recording:
        requestEnd(true);
        break;
    case LooperState::playing:
    case LooperState::overdubbing:
        stopPlaying();
        current = LooperState::stopped;
        break;
    case LooperState::stopped:
        startPlaying(0);
        break;
    }
}

void Looper::undo() noexcept {
    if (current == LooperState::empty && wasCleared) {
        wasCleared = false;
        current = LooperState::stopped;
        return;
    }
    const bool hasLoop = current == LooperState::playing || current == LooperState::overdubbing ||
                         current == LooperState::stopped;
    if (!hasLoop || !memory.hasLayer()) {
        return;
    }
    memory.dropLayer();
    overdubGain.setTarget(0.0F);
    overdubGain.reset();
    if (current != LooperState::stopped) {
        undoFadeLeft = undoFadeLength;
        current = LooperState::playing;
    }
}

void Looper::clear() noexcept {
    if (current == LooperState::empty) {
        return;
    }
    if (current == LooperState::waiting) {
        cue.cancel();
    } else if (current != LooperState::recording) {
        wasCleared = true;
        stopPlaying();
    }
    metronome.holdGrid(false);
    current = LooperState::empty;
}

void Looper::beginRecording(int start, int numSamples) noexcept {
    const int fadeLength = static_cast<int>(beforeStart.size());
    for (int i = 0; i < fadeLength; ++i) {
        beforeStart[static_cast<std::size_t>(i)] =
            recent.framesAgo(numSamples - start + fadeLength - i);
    }
    memory.begin();
    for (int age = numSamples - start; age > 0; --age) {
        memory.append(recent.framesAgo(age));
    }

    fitsBars = wholeBars;
    if (!metronome.isGridInUse()) {
        metronome.setGridPosition(0, start);
    }
    const int bar = metronome.grid().samplesPerBar();
    gridOffset = ((metronome.grid().position() + start) % bar + bar) % bar;
    metronome.holdGrid(fitsBars);
    barLength = fitsBars ? bar : 0;
    isEnding = false;
    stopsAtEnd = false;
    wasCleared = false;
    endLength = longestLoop();
    current = LooperState::recording;
}

int Looper::longestLoop() const noexcept {
    const int bar = metronome.grid().samplesPerBar();
    const int bars = fitsBars ? memory.capacity() / bar : 0;
    return bars > 0 ? bars * bar : memory.capacity();
}

void Looper::requestEnd(bool shouldStop) noexcept {
    stopsAtEnd = shouldStop;
    if (isEnding) {
        return; // It only waits for the end of the bar.
    }
    isEnding = true;
    const int recorded = memory.length();
    if (fitsBars) {
        const int bar = metronome.grid().samplesPerBar();
        const int bars = std::max(1, (recorded + bar / 2) / bar);
        endLength = std::min(bars * bar, longestLoop());
        barLength = bar;
    } else {
        endLength = std::max(recorded, static_cast<int>(minimumSeconds * sampleRate));
    }
    if (recorded >= endLength) {
        finishRecording();
    }
}

void Looper::finishRecording() noexcept {
    // The end of the bar may have passed already. Then the loop is late as well.
    const int late = memory.length() - endLength;
    memory.finish(endLength, beforeStart);
    if (stopsAtEnd) {
        current = LooperState::stopped;
        position = 0;
        metronome.holdGrid(false);
    } else {
        startPlaying(late % memory.length());
    }
}

void Looper::startPlaying(int fromPosition) noexcept {
    position = fromPosition;
    playGain.setTarget(1.0F);
    current = LooperState::playing;
}

void Looper::stopPlaying() noexcept {
    playGain.setTarget(0.0F);
    overdubGain.setTarget(0.0F);
    metronome.holdGrid(false);
}

void Looper::afterRig(engine::AudioBlock output) noexcept {
    recent.push(output);
    volumeGain.setTarget(volume);
    memory.copyAhead(output.numSamples());

    if (recordingStart) {
        beginRecording(*recordingStart, output.numSamples());
        recordingStart.reset();
    } else {
        for (int i = 0; i < output.numSamples(); ++i) {
            const auto sample = static_cast<std::size_t>(i);
            if (current == LooperState::recording) {
                memory.append(frameAt(output, sample));
                if (memory.length() >= endLength) {
                    finishRecording(); // Plays from the next sample on.
                }
            } else if (isSounding()) {
                followGrid(i);
                playSample(output, sample);
                moveOn();
            }
        }
    }
    show();
    shownBlocks = shownBlocks + 1;
}

void Looper::playSample(engine::AudioBlock output, std::size_t sample) noexcept {
    const auto live = frameAt(output, sample);
    auto loop = memory.read(position);
    if (undoFadeLeft > 0) {
        const float amount = static_cast<float>(undoFadeLeft) / static_cast<float>(undoFadeLength);
        loop = blend(loop, memory.readDropped(position), amount);
        --undoFadeLeft;
    }
    if (const float gain = overdubGain.next(); gain > 0.0F) {
        memory.add(position, {gain * live[0], gain * live[1]});
    }
    const float gain = playGain.next() * volumeGain.next();
    if (output.numChannels() == 1) {
        output.channel(0)[sample] += 0.5F * gain * (loop[0] + loop[1]);
        return;
    }
    for (int channel = 0; channel < output.numChannels(); ++channel) {
        output.channel(channel)[sample] += gain * loop.at(static_cast<std::size_t>(channel));
    }
}

void Looper::moveOn() noexcept {
    position = position + 1 == memory.length() ? 0 : position + 1;
    if (!isSounding()) {
        position = 0;
        undoFadeLeft = 0;
    }
}

/// Keeps the beats of the metronome and a loop of whole bars together. Moves the
/// beats only if the loop was stopped or the tempo changed in between.
void Looper::followGrid(int sampleInBlock) noexcept {
    const bool isPlaying = current == LooperState::playing || current == LooperState::overdubbing;
    if (!isPlaying || position != 0 || barLength == 0) {
        return;
    }
    const bool hasSameBars = metronome.grid().samplesPerBar() == barLength;
    metronome.holdGrid(hasSameBars);
    if (hasSameBars) {
        metronome.setGridPosition(gridOffset, sampleInBlock);
    }
}

bool Looper::isSounding() const noexcept {
    return current == LooperState::playing || current == LooperState::overdubbing ||
           playGain.isRamping() || overdubGain.isRamping();
}

bool Looper::isFading() const noexcept {
    const bool isSilencing = current == LooperState::stopped || current == LooperState::empty;
    return undoFadeLeft > 0 || (isSilencing && isSounding());
}

void Looper::show() noexcept {
    shownState = current;
    shownCanUndo = current == LooperState::empty
                       ? wasCleared
                       : current != LooperState::waiting && current != LooperState::recording &&
                             memory.hasLayer();
    const bool hasLength = current != LooperState::empty && current != LooperState::waiting;
    shownLength = hasLength ? memory.length() / sampleRate : 0.0;
    shownPosition = hasLength ? position / sampleRate : 0.0;
}

} // namespace valtor::standalone
