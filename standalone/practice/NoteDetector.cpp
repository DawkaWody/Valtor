#include "standalone/practice/NoteDetector.h"

#include <algorithm>
#include <cmath>

namespace valtor::standalone {

namespace {

/// Longer than one cycle of 50 Hz hum, so that every window sees its peak.
constexpr double windowSeconds = 0.025;
/// Longer than half a cycle of 50 Hz.
constexpr double quietGapSeconds = 0.012;
constexpr double longestRiseSeconds = 0.02;
constexpr double confirmSeconds = 0.02;
constexpr double crackleSeconds = 0.005;
constexpr double marginSeconds = 0.004;

constexpr float lowestNoteLevel = 0.008F;   // -42 dB
constexpr float lowestSoundLevel = 0.0018F; // -55 dB
constexpr float noteAboveBackground = 4.0F; // 12 dB
constexpr float soundAboveBackground = 1.5F;
/// How much of its first peak a note keeps for a moment, unlike a crackle.
constexpr float lastingShare = 0.1F;

static_assert(
    longestRiseSeconds + confirmSeconds + marginSeconds < NoteDetector::maximumLookBackSeconds
);

int toSamples(double seconds, double sampleRate) {
    return std::max(1, static_cast<int>(seconds * sampleRate));
}

} // namespace

void NoteDetector::prepare(double sampleRate) {
    windowLength = toSamples(windowSeconds, sampleRate);
    quietGap = toSamples(quietGapSeconds, sampleRate);
    longestRise = toSamples(longestRiseSeconds, sampleRate);
    margin = toSamples(marginSeconds, sampleRate);
    confirmLength = toSamples(confirmSeconds, sampleRate);
    crackleLength = toSamples(crackleSeconds, sampleRate);
    windowPeaks.fill(0.0F);
    windowPeak = 0.0F;
    samplesInWindow = 0;
    background = 0.0F;
    samplesSinceSound = quietGap;
    soundAge = 0;
    startListening();
}

void NoteDetector::startListening() noexcept {
    isCandidate = false;
}

std::optional<int> NoteDetector::findNote(std::span<const float> guitar) noexcept {
    std::optional<int> note;
    for (std::size_t i = 0; i < guitar.size(); ++i) {
        const auto level = std::abs(guitar[i]);
        const auto age = findOnset(level);
        if (age && !note) {
            note = static_cast<int>(i) - *age;
        }
        followBackground(level);
    }
    return note;
}

void NoteDetector::followBackground(float level) noexcept {
    windowPeak = std::max(windowPeak, level);
    if (++samplesInWindow < windowLength) {
        return;
    }
    windowPeaks[currentWindow] = windowPeak;
    currentWindow = (currentWindow + 1) % numWindows;
    background = *std::ranges::min_element(windowPeaks);
    windowPeak = 0.0F;
    samplesInWindow = 0;
}

std::optional<int> NoteDetector::findOnset(float level) noexcept {
    samplesSinceSound = std::min(samplesSinceSound + 1, quietGap);
    soundAge = std::min(soundAge + 1, longestRise);
    if (level > std::max(lowestSoundLevel, soundAboveBackground * background)) {
        if (samplesSinceSound == quietGap) {
            soundAge = 0;
        }
        samplesSinceSound = 0;
    }

    const float noteLevel = std::max(lowestNoteLevel, noteAboveBackground * background);
    if (!isCandidate) {
        if (level > noteLevel) {
            isCandidate = true;
            hasLasted = false;
            candidateAge = 0;
            riseLength = soundAge;
            candidatePeak = level;
        }
        return std::nullopt;
    }
    ++candidateAge;
    if (candidateAge <= crackleLength) {
        candidatePeak = std::max(candidatePeak, level);
    } else {
        const float lastingLevel = std::max(0.5F * noteLevel, lastingShare * candidatePeak);
        hasLasted = hasLasted || level > lastingLevel;
    }
    if (candidateAge < confirmLength) {
        return std::nullopt;
    }
    isCandidate = false;
    return hasLasted ? std::optional{candidateAge + riseLength + margin} : std::nullopt;
}

} // namespace valtor::standalone
