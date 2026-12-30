#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace valtor::standalone {

/// Carries sound between the audio thread and a disk thread without locks. One
/// thread pushes and one pops.
class AudioFifo {
public:
    AudioFifo(int numChannels, int capacity);

    /// Only while neither thread uses it.
    void reset() { fifo.reset(); }

    /// Adds all samples, or none if they don't fit.
    [[nodiscard]] bool push(const float* const* channels, int numSamples) noexcept;

    /// Takes up to this many samples and returns how many there were.
    [[nodiscard]] int pop(float* const* channels, int maximumSamples) noexcept;

    [[nodiscard]] int numReady() const noexcept { return fifo.getNumReady(); }

    [[nodiscard]] int freeSpace() const noexcept { return fifo.getFreeSpace(); }

private:
    juce::AbstractFifo fifo;
    juce::AudioBuffer<float> samples;
};

} // namespace valtor::standalone
