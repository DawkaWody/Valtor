#include "ui/components/LevelMeter.h"

#include "engine/dsp/Decibels.h"
#include "ui/theme/Colours.h"

namespace valtor::ui {

void LevelMeter::update(float peakGain) {
    const float peakDb = juce::jlimit(lowestDb, highestDb, engine::gainToDecibels(peakGain));
    const float newDb = juce::jmax(peakDb, shownDb - fallPerUpdateDb, lowestDb);
    if (!juce::approximatelyEqual(newDb, shownDb)) {
        shownDb = newDb;
        repaint();
    }
}

void LevelMeter::paint(juce::Graphics& graphics) {
    constexpr float cornerSize = 3.0F;
    auto bounds = getLocalBounds().toFloat();
    graphics.setColour(colours::outline);
    graphics.fillRoundedRectangle(bounds, cornerSize);

    const bool isUpright = bounds.getHeight() >= bounds.getWidth();
    const float length = isUpright ? bounds.getHeight() : bounds.getWidth();
    const float filled = juce::jmap(shownDb, lowestDb, highestDb, 0.0F, length);
    graphics.setColour(shownDb >= 0.0F ? colours::meterClipping : colours::meterNormal);
    graphics.fillRoundedRectangle(
        isUpright ? bounds.removeFromBottom(filled) : bounds.removeFromLeft(filled), cornerSize
    );
}

} // namespace valtor::ui
