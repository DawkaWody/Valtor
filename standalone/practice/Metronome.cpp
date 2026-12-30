#include "standalone/practice/Metronome.h"

#include "engine/dsp/Decibels.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace valtor::standalone {

namespace {

constexpr double clickSeconds = 0.04;
constexpr double clickDecaySeconds = 0.006;
constexpr double beatFrequency = 1100.0;
constexpr double accentFrequency = 1650.0;
constexpr double beatLevel = 0.6; // The accent is also louder.
constexpr double accentLevel = 1.0;

/// A short, fading tone. It starts at zero and ends at about -58 dB.
std::vector<float> makeClick(double sampleRate, double frequency, double level) {
    std::vector<float> click(static_cast<std::size_t>(clickSeconds * sampleRate));
    for (std::size_t i = 0; i < click.size(); ++i) {
        const double seconds = static_cast<double>(i) / sampleRate;
        const double tone = std::sin(2.0 * std::numbers::pi * frequency * seconds);
        click[i] = static_cast<float>(level * tone * std::exp(-seconds / clickDecaySeconds));
    }
    return click;
}

} // namespace

Metronome::Metronome() {
    setVolumeDb(defaultVolumeDb);
}

void Metronome::setTempo(double beatsPerMinute) noexcept {
    wantedTempo = std::clamp(beatsPerMinute, TempoGrid::minimumTempo, TempoGrid::maximumTempo);
}

void Metronome::setBeatsPerBar(int beats) noexcept {
    wantedBeatsPerBar = std::clamp(beats, 1, TempoGrid::maximumBeatsPerBar);
}

void Metronome::setVolumeDb(float volumeDb) noexcept {
    volume = volumeDb <= minimumVolumeDb
                 ? 0.0F
                 : engine::decibelsToGain(std::min(volumeDb, maximumVolumeDb));
}

void Metronome::prepare(double newSampleRate, int /*maximumBlockSize*/) {
    sampleRate = newSampleRate;
    beatSound = makeClick(sampleRate, beatFrequency, beatLevel);
    accentSound = makeClick(sampleRate, accentFrequency, accentLevel);
    sound = nullptr;
    gain.setTarget(volume);
    gain.prepare(sampleRate);
    tempoGrid.set(sampleRate, wantedTempo, wantedBeatsPerBar);
    tempoGrid.setPosition(0);
    isPlaying = false;
    isHeld = false;
    requestedClickEnd = 0;
}

void Metronome::setGridPosition(int samplesIntoBar, int sampleInBlock) noexcept {
    tempoGrid.setPosition(samplesIntoBar - sampleInBlock);
}

void Metronome::clickBefore(int sampleInBlock) noexcept {
    requestedClickEnd = std::max(requestedClickEnd, sampleInBlock);
}

void Metronome::afterRig(engine::AudioBlock output) noexcept {
    const bool shouldPlay = on;
    if (shouldPlay && !isGridInUse() && requestedClickEnd == 0) {
        tempoGrid.setPosition(0); // The first click comes at once.
    }
    isPlaying = shouldPlay;
    gain.setTarget(volume);

    for (int i = 0; i < output.numSamples(); ++i) {
        if (tempoGrid.isOnBeat() && (isPlaying || i < requestedClickEnd)) {
            startClick();
        }
        const float click = gain.next() * nextClickSample();
        for (int channel = 0; channel < output.numChannels(); ++channel) {
            output.channel(channel)[static_cast<std::size_t>(i)] += click;
        }
        tempoGrid.advance();
    }

    shownBeat = isPlaying || requestedClickEnd > 0 ? tempoGrid.currentBeat() : -1;
    requestedClickEnd = 0;
    // Only here, so that all tools see the same tempo during a block.
    tempoGrid.set(sampleRate, wantedTempo, wantedBeatsPerBar);
}

void Metronome::startClick() noexcept {
    sound = tempoGrid.currentBeat() == 0 ? &accentSound : &beatSound;
    soundPosition = 0;
}

float Metronome::nextClickSample() noexcept {
    if (sound == nullptr || soundPosition >= sound->size()) {
        return 0.0F;
    }
    return (*sound)[soundPosition++];
}

} // namespace valtor::standalone
