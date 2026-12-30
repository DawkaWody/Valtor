#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <memory>

namespace valtor::standalone {

/// Opens a sound file. Returns nothing if it can't be read.
[[nodiscard]] std::unique_ptr<juce::AudioFormatReader> openSoundFile(const juce::File& file);

/// Reads a sound file piece by piece at the rate of the audio device, once or in a loop.
/// Both ends of the file fade for a moment, so that the loop doesn't click.
class TakeReader {
public:
    static constexpr int numChannels = 2;
    static constexpr int maximumBlockSize = 4096;

    /// The file must be mono or stereo. A mono file fills both channels.
    TakeReader(std::unique_ptr<juce::AudioFormatReader> file, double deviceRate);

    /// Fills both channels. Returns how many samples there were before the end, which is
    /// never reached in a loop.
    [[nodiscard]] int read(float* const* channels, int numSamples, bool shouldLoop);

private:
    /// Reads at the rate of the file, with silence behind its end.
    void readFile(juce::int64 start, int numSamples, bool shouldLoop);
    [[nodiscard]] float fadeAt(juce::int64 sample) const;

    std::unique_ptr<juce::AudioFormatReader> source;
    juce::int64 length;
    double speedRatio;
    int fadeLength;
    juce::int64 position = 0;
    juce::AudioBuffer<float> piece;
    std::array<juce::WindowedSincInterpolator, numChannels> interpolators;
};

} // namespace valtor::standalone
