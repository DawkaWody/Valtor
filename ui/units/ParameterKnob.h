#pragma once

#include "engine/core/UnitDescription.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace valtor::ui {

/// A labelled knob made from a parameter description. Double-click resets it.
class ParameterKnob final : public juce::Component {
public:
    ParameterKnob(const engine::ParameterDescription& description, juce::Colour colour);

    void setValue(float value);

    [[nodiscard]] bool isBeingDragged() const { return slider.isMouseButtonDown(); }

    /// Shows which slot a DAW moves the knob with. Negative means none.
    void setAutomationSlot(int slot);

    [[nodiscard]] float value() const;

    void resized() override;

    // These come in this order, with at least one change between start and end
    // unless the knob was only clicked.
    std::function<void()> onEditStarted;
    std::function<void(float)> onValueChange;
    std::function<void()> onEditFinished;

private:
    juce::Label label;
    juce::Slider slider;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ParameterKnob)
};

} // namespace valtor::ui
