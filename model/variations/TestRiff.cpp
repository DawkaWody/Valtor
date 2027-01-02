#include "model/variations/TestRiff.h"

#include "model/variations/RandomSequence.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <utility>

namespace valtor::model {

namespace {

/// Levels of common pickups through a well set interface.
constexpr float normalPeak = 0.2F;
constexpr float hardPeak = 0.7F;

constexpr std::array noteFrequencies{110.0, 246.9, 164.8};
constexpr std::array strumFrequencies{82.4, 123.5, 164.8, 207.7, 246.9, 329.6};
constexpr double secondsPerNote = 0.12;
constexpr double strumSeconds = 0.14;
constexpr double endSeconds = 0.25;
/// How quickly damped strings fall silent.
constexpr double dampingSeconds = 0.01;

std::size_t samplesIn(double seconds) {
    return static_cast<std::size_t>(seconds * TestRiff::sampleRate);
}

/// Adds a plucked string, made with the Karplus-Strong method.
void addString(std::span<float> sound, double frequency, RandomSequence& random) {
    std::vector<float> string(static_cast<std::size_t>(TestRiff::sampleRate / frequency));
    float smoothed = 0.0F;
    for (float& sample : string) {
        smoothed += 0.5F * (2.0F * random.nextShare() - 1.0F - smoothed);
        sample = smoothed;
    }
    float previous = 0.0F;
    for (std::size_t i = 0; i < sound.size(); ++i) {
        float& sample = string[i % string.size()];
        sound[i] += sample;
        sample = 0.498F * (std::exchange(previous, sample) + sample);
    }
}

void setPeak(std::span<float> sound, float wanted) {
    float peak = 0.0F;
    for (const float sample : sound) {
        peak = std::max(peak, std::abs(sample));
    }
    for (float& sample : sound) {
        sample *= wanted / peak;
    }
}

} // namespace

TestRiff makeTestRiff() {
    RandomSequence random{1};
    const auto noteLength = samplesIn(secondsPerNote);
    TestRiff riff;
    riff.hardStart = noteFrequencies.size() * noteLength;
    riff.hardEnd = riff.hardStart + samplesIn(strumSeconds);
    riff.samples.assign(riff.hardEnd + samplesIn(endSeconds), 0.0F);

    const std::span all{riff.samples};
    for (std::size_t note = 0; note < noteFrequencies.size(); ++note) {
        const auto sound = all.subspan(note * noteLength, noteLength);
        addString(sound, noteFrequencies[note], random);
        setPeak(sound, normalPeak);
    }
    const auto strum = all.subspan(riff.hardStart);
    for (const double frequency : strumFrequencies) {
        addString(strum, frequency, random);
    }
    setPeak(strum, hardPeak);
    for (std::size_t i = riff.hardEnd; i < riff.samples.size(); ++i) {
        const auto seconds = static_cast<double>(i - riff.hardEnd) / TestRiff::sampleRate;
        riff.samples[i] *= static_cast<float>(std::exp(-seconds / dampingSeconds));
    }
    return riff;
}

} // namespace valtor::model
