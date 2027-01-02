#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::standalone {

/// Text such as "1:05.30", or "1:05" without the fraction.
[[nodiscard]] juce::String timeText(double seconds, bool withFraction);

/// Understands "1:05.3" as well as plain seconds.
[[nodiscard]] double secondsFromText(const juce::String& text);

/// Shows and changes where a track is playing, and marks the section that repeats.
class TrackPositionBar final : public juce::Slider {
public:
    TrackPositionBar();

    /// In seconds. An empty range shows no section.
    void showLoop(juce::Range<double> section);

    void paint(juce::Graphics& graphics) override;

private:
    juce::Range<double> loop;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackPositionBar)
};

} // namespace valtor::standalone
