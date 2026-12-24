#pragma once

#include "engine/analysis/MusicalNote.h"
#include "engine/analysis/SampleTap.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace valtor::ui {

/// Where the tuner listens.
struct TunerSource {
    const engine::SampleTap& samples;
    std::function<double()> sampleRate;
};

/// An always-visible tuner: the nearest note and how far off it is.
class TunerView final : public juce::Component, private juce::Timer {
public:
    explicit TunerView(TunerSource tunerSource);

    /// Listens once and shows the result. Runs by itself on a timer.
    void update();

    /// The note on screen, or nothing while no note sounds.
    [[nodiscard]] const std::optional<engine::MusicalNote>& shownNote() const { return note; }

    void paint(juce::Graphics& graphics) override;

private:
    void timerCallback() override { update(); }

    [[nodiscard]] std::optional<engine::MusicalNote> listen();
    void show(const engine::MusicalNote& heard);
    void paintScale(juce::Graphics& graphics, juce::Rectangle<float> area) const;

    TunerSource source;
    std::vector<float> recent;
    std::optional<engine::MusicalNote> note;
    int updatesSinceHeard = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TunerView)
};

} // namespace valtor::ui
