#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::ui {

/// A level bar that jumps up at once and falls back slowly. It rises, or grows to the
/// right if it is wider than high.
class LevelMeter : public juce::Component {
public:
    /// Call at a steady rate with the highest gain since the last call.
    void update(float peakGain);

    void paint(juce::Graphics& graphics) override;

private:
    static constexpr float lowestDb = -60.0F;
    static constexpr float highestDb = 6.0F;
    static constexpr float fallPerUpdateDb = 1.5F;

    float shownDb = lowestDb;
};

} // namespace valtor::ui
