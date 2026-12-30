#include "standalone/practice/StretchedReader.h"

#include <algorithm>
#include <bit>
#include <cassert>

namespace valtor::standalone {

namespace {

/// Reading a frame is much less work than changing one.
constexpr int readsPerFrame = 8;

constexpr int framesToRead(int numReads) noexcept {
    return (numReads + readsPerFrame - 1) / readsPerFrame;
}

} // namespace

StretchedReader::StretchedReader(const BackingTrack& trackToRead)
    : reader(trackToRead) {
    stretcher.prepare(trackToRead.sampleRate());
    const auto startLength = static_cast<std::size_t>(stretcher.startLength());
    for (auto& channel : input) {
        channel.assign(startLength, 0.0F);
    }
    // Enough for what is read ahead at the highest speed.
    const auto historyLength = std::bit_ceil(4 * startLength);
    placeOfInput.assign(historyLength, 0);
    inputOfOutput.assign(historyLength, 0);
}

std::size_t StretchedReader::wrapped(std::int64_t index) const noexcept {
    return static_cast<std::size_t>(index) & (placeOfInput.size() - 1);
}

void StretchedReader::start(
    std::int64_t position, TrackLoop newLoop, TrackTuning newTuning
) noexcept {
    startPosition = position;
    historyLeft = stretcher.startLength();
    loop = newLoop;
    reader.setLoop(loop);
    reader.restartAt(position + stretcher.inputLatency() - historyLeft);
    numRead = 0;
    numWorked = 0;
    inputRemainder = 0;
    outputLength = 0;
    outputIndex = 0;
    tuning = newTuning;
    stretcher.setPitch(static_cast<float>(tuning.semitones));
    stretcher.reset();
}

int StretchedReader::delay() const noexcept {
    return framesToRead(stretcher.startLength()) + stretcher.outputLatency();
}

int StretchedReader::framesUntilReady() const noexcept {
    const std::int64_t workLeft = stretcher.outputLatency() - numWorked + outputLength;
    return framesToRead(historyLeft) + static_cast<int>(std::max<std::int64_t>(0, workLeft));
}

void StretchedReader::prepareAhead(int maximumFrames) noexcept {
    int left = std::min(maximumFrames, framesUntilReady());
    while (left > 0) {
        int length = std::min(left, chunkLength);
        if (historyLeft > 0) {
            length = std::min(length, framesToRead(historyLeft));
            readHistory(length * readsPerFrame);
        } else {
            work(length);
            outputLength = 0; // Belongs to the time before the start.
        }
        left -= length;
    }
}

void StretchedReader::readHistory(int maximumFrames) noexcept {
    const int numFrames = std::min(maximumFrames, historyLeft);
    for (int i = 0; i < numFrames; ++i) {
        readInto(static_cast<std::size_t>(numRead));
    }
    historyLeft -= numFrames;
    if (historyLeft == 0) {
        stretcher.start(
            {input[0].data(), input[1].data()},
            static_cast<double>(tuning.speedPercent) / TrackTuning::normalSpeed
        );
    }
}

void StretchedReader::readInto(std::size_t index) noexcept {
    placeOfInput[wrapped(numRead++)] = reader.position();
    const auto frame = reader.next();
    input[0][index] = frame[0];
    input[1][index] = frame[1];
}

void StretchedReader::work(int numFrames) noexcept {
    const int due = inputRemainder + numFrames * tuning.speedPercent;
    const int numInputs = due / TrackTuning::normalSpeed;
    inputRemainder = due % TrackTuning::normalSpeed;

    const std::int64_t current = numRead - stretcher.inputLatency();
    for (int i = 0; i < numFrames; ++i) {
        inputOfOutput[wrapped(numWorked++)] = current + i * numInputs / numFrames;
    }
    for (std::size_t i = 0; i < static_cast<std::size_t>(numInputs); ++i) {
        readInto(i);
    }
    stretcher.process(
        {input[0].data(), input[1].data()},
        numInputs,
        {output[0].data(), output[1].data()},
        numFrames
    );
    outputLength = numFrames;
    outputIndex = 0;
}

BackingTrack::Frame StretchedReader::next() noexcept {
    assert(framesUntilReady() == 0);
    if (outputIndex == outputLength) {
        work(chunkLength);
    }
    const auto index = static_cast<std::size_t>(outputIndex++);
    return {output[0].at(index), output[1].at(index)};
}

void StretchedReader::setTuning(TrackTuning newTuning) noexcept {
    if (newTuning.semitones != tuning.semitones) {
        stretcher.setPitch(static_cast<float>(newTuning.semitones));
    }
    tuning = newTuning;
}

std::int64_t StretchedReader::inputAfter(int numFrames) const noexcept {
    assert(numWorked > 0);
    const std::int64_t nextOutput = numWorked - (outputLength - outputIndex) + numFrames;
    const std::int64_t heard = std::max<std::int64_t>(0, nextOutput - stretcher.outputLatency());
    return inputOfOutput[wrapped(std::min(heard, numWorked - 1))];
}

std::int64_t StretchedReader::positionAfter(int numFrames) const noexcept {
    return numWorked == 0 ? startPosition : placeOfInput[wrapped(inputAfter(numFrames))];
}

bool StretchedReader::setLoop(TrackLoop newLoop) noexcept {
    if (newLoop == loop) {
        return true;
    }
    const std::int64_t source = inputAfter(0);
    const bool hasJumpedAhead =
        reader.position() - placeOfInput[wrapped(source)] != numRead - source;
    const bool isBeforeEnd =
        !reader.canRepeat(newLoop) || reader.position() < newLoop.end - reader.minimumLoop();
    if (hasJumpedAhead || !isBeforeEnd) {
        return false;
    }
    loop = newLoop;
    reader.setLoop(loop);
    return true;
}

} // namespace valtor::standalone
