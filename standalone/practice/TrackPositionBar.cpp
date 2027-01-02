#include "standalone/practice/TrackPositionBar.h"

#include "ui/theme/Colours.h"

#include <algorithm>
#include <cmath>

namespace valtor::standalone {

namespace {

constexpr int secondsPerMinute = 60;
constexpr int hundredths = 100;
constexpr float loopOpacity = 0.35F;

} // namespace

juce::String timeText(double seconds, bool withFraction) {
    const auto total = static_cast<int>(
        withFraction ? std::round(std::max(seconds, 0.0) * hundredths)
                     : std::floor(std::max(seconds, 0.0)) * hundredths
    );
    const int wholeSeconds = total / hundredths;
    const auto text = juce::String{wholeSeconds / secondsPerMinute} + ":" +
                      juce::String{wholeSeconds % secondsPerMinute}.paddedLeft('0', 2);
    return withFraction ? text + "." + juce::String{total % hundredths}.paddedLeft('0', 2) : text;
}

double secondsFromText(const juce::String& text) {
    const auto minutes = text.contains(":") ? text.upToFirstOccurrenceOf(":", false, false) : "";
    const auto seconds = text.fromLastOccurrenceOf(":", false, false).replaceCharacter(',', '.');
    return minutes.getDoubleValue() * secondsPerMinute + seconds.getDoubleValue();
}

TrackPositionBar::TrackPositionBar()
    : Slider(LinearHorizontal, NoTextBox) {
    setTitle(TRANS("Position in the track"));
    setWantsKeyboardFocus(true);
    // Moving through the track while dragging would sound like a scratched record.
    setChangeNotificationOnlyOnRelease(true);
}

void TrackPositionBar::showLoop(juce::Range<double> section) {
    if (loop != section) {
        loop = section;
        repaint();
    }
}

void TrackPositionBar::paint(juce::Graphics& graphics) {
    if (!loop.isEmpty()) {
        const float left = getPositionOfValue(loop.getStart());
        const float right = getPositionOfValue(loop.getEnd());
        const auto area = getLocalBounds().toFloat().withLeft(left).withRight(right);
        graphics.setColour(ui::colours::accent.withAlpha(loopOpacity));
        graphics.fillRect(area);
    }
    Slider::paint(graphics);
    if (hasKeyboardFocus(true)) {
        graphics.setColour(ui::colours::accent);
        graphics.drawRect(getLocalBounds());
    }
}

} // namespace valtor::standalone
