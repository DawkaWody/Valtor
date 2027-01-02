#pragma once

#include "engine/modulators/ModulatorDescription.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <span>

namespace valtor::ui {

/// The levels of a step sequencer as a row of bars.
class StepLevels final : public juce::Component {
public:
    StepLevels();

    /// Shows one level from -100 to 100 for each step in use.
    void setLevels(std::span<const float> levels);

    [[nodiscard]] juce::Slider& bar(int step) { return bars.at(static_cast<std::size_t>(step)); }

    void resized() override;

    std::function<void(int step, float level)> onChanged;
    /// Called after each finished change.
    std::function<void()> onEditFinished;

private:
    std::array<juce::Slider, engine::maximumSequencerSteps> bars;
    int numSteps = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StepLevels)
};

} // namespace valtor::ui
