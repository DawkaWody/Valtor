#include "standalone/recorder/TakeReader.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr double fadeSeconds = 0.003;
constexpr double fastestRatio = 32.0;

} // namespace

std::unique_ptr<juce::AudioFormatReader> openSoundFile(const juce::File& file) {
    auto stream = file.createInputStream();
    if (stream == nullptr) {
        return nullptr;
    }
    std::unique_ptr<juce::AudioFormatReader> reader{
        juce::WavAudioFormat{}.createReaderFor(stream.release(), true)
    };
    const bool isUsable = reader != nullptr && reader->sampleRate > 0.0 &&
                          reader->lengthInSamples > 0 &&
                          std::cmp_less_equal(reader->numChannels, TakeReader::numChannels);
    return isUsable ? std::move(reader) : nullptr;
}

TakeReader::TakeReader(std::unique_ptr<juce::AudioFormatReader> file, double deviceRate)
    : source(std::move(file))
    , length(source->lengthInSamples)
    , speedRatio(std::clamp(source->sampleRate / deviceRate, 1.0 / fastestRatio, fastestRatio))
    , fadeLength(juce::jmax(1, juce::roundToInt(fadeSeconds * source->sampleRate)))
    , piece(numChannels, static_cast<int>(std::ceil(maximumBlockSize * speedRatio)) + 2) {}

float TakeReader::fadeAt(juce::int64 sample) const {
    const auto distance = std::min(sample, length - 1 - sample);
    return distance >= fadeLength ? 1.0F
                                  : static_cast<float>(distance) / static_cast<float>(fadeLength);
}

void TakeReader::readFile(juce::int64 start, int numSamples, bool shouldLoop) {
    piece.clear(0, numSamples);
    for (int done = 0; done < numSamples;) {
        const auto place = shouldLoop ? (start + done) % length : start + done;
        if (place >= length) {
            return;
        }
        const int count =
            static_cast<int>(std::min<juce::int64>(numSamples - done, length - place));
        source->read(&piece, done, count, place, true, true);
        const bool isNearEnd = place < fadeLength || place + count > length - fadeLength;
        for (int channel = 0; channel < numChannels && isNearEnd; ++channel) {
            float* samples = piece.getWritePointer(channel, done);
            for (int i = 0; i < count; ++i) {
                samples[i] *= fadeAt(place + i);
            }
        }
        done += count;
    }
}

int TakeReader::read(float* const* channels, int numSamples, bool shouldLoop) {
    jassert(numSamples <= maximumBlockSize);
    if (shouldLoop && position >= length) {
        position = 0; // The loop was switched on after the end was read.
    }
    if (juce::approximatelyEqual(speedRatio, 1.0)) {
        readFile(position, numSamples, shouldLoop);
        for (int channel = 0; channel < numChannels; ++channel) {
            std::copy_n(piece.getReadPointer(channel), numSamples, channels[channel]);
        }
        const auto left = std::clamp<juce::int64>(length - position, 0, numSamples);
        position += numSamples;
        if (shouldLoop) {
            position %= length;
            return numSamples;
        }
        return static_cast<int>(left);
    }

    readFile(position, piece.getNumSamples(), shouldLoop);
    int numUsed = 0;
    for (int channel = 0; channel < numChannels; ++channel) {
        numUsed =
            interpolators.at(static_cast<std::size_t>(channel))
                .process(speedRatio, piece.getReadPointer(channel), channels[channel], numSamples);
    }
    // What the file still had, at the rate of the device.
    const auto left = std::max<juce::int64>(length - position, 0);
    position += numUsed;
    if (shouldLoop) {
        position %= length;
        return numSamples;
    }
    return left >= numUsed ? numSamples : static_cast<int>(static_cast<double>(left) / speedRatio);
}

} // namespace valtor::standalone
