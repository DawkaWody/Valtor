#pragma once

#include "standalone/audio/AudioTool.h"
#include "standalone/practice/Metronome.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace valtor::standalone {

/// Tells the rig the tempo and beats of the metronome, as a DAW would. The tempo
/// counts even if nothing clicks, but the beats only while something follows them.
///
/// It must come just before the metronome in the chain, because other tools may
/// move the beats.
class MetronomePlayHead final : public AudioTool, public juce::AudioPlayHead {
public:
    explicit MetronomePlayHead(const Metronome& metronomeToFollow)
        : metronome(metronomeToFollow) {}

    void prepare(double newSampleRate, int /*maximumBlockSize*/) override {
        sampleRate = newSampleRate;
    }

    void beforeRig(std::span<float> guitar) noexcept override;

    /// Audio thread, while the rig plays.
    [[nodiscard]] juce::Optional<PositionInfo> getPosition() const override { return position; }

private:
    const Metronome& metronome;
    double sampleRate = 48000.0;
    /// The metronome only knows its place in the bar, but modulators may take longer.
    double barStart = 0.0;
    double lastBeatInBar = 0.0;
    PositionInfo position;
};

} // namespace valtor::standalone
