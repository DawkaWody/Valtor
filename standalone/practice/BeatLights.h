#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::standalone {

/// One light for each beat of the bar. The one that sounds is lit.
class BeatLights final : public juce::Component {
public:
    BeatLights();

    /// No beat is lit below zero.
    void show(int beatsPerBar, int soundingBeat);

    void paint(juce::Graphics& graphics) override;

private:
    int numBeats = 0;
    int litBeat = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BeatLights)
};

} // namespace valtor::standalone
