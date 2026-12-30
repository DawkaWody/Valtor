#include "standalone/practice/BeatLights.h"

#include "ui/theme/Colours.h"

namespace valtor::standalone {

namespace {

constexpr int spacing = 16;
constexpr float diameter = 10.0F;

} // namespace

BeatLights::BeatLights() {
    setInterceptsMouseClicks(false, false);
    setAccessible(false); // Too fast to be read out.
}

void BeatLights::show(int beatsPerBar, int soundingBeat) {
    if (beatsPerBar != numBeats || soundingBeat != litBeat) {
        numBeats = beatsPerBar;
        litBeat = soundingBeat;
        repaint();
    }
}

void BeatLights::paint(juce::Graphics& graphics) {
    const auto accent = ui::colours::accent;
    for (int beat = 0; beat < numBeats; ++beat) {
        const auto light = getLocalBounds()
                               .withX(beat * spacing)
                               .withWidth(spacing)
                               .toFloat()
                               .withSizeKeepingCentre(diameter, diameter);
        graphics.setColour(beat == litBeat ? accent : ui::colours::outline);
        graphics.fillEllipse(light);
        if (beat == 0) {
            graphics.setColour(accent);
            graphics.drawEllipse(light, 1.0F);
        }
    }
}

} // namespace valtor::standalone
