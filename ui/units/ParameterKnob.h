#pragma once

#include "engine/core/UnitDescription.h"
#include "model/rig/RigController.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace valtor::ui {

/// A labelled knob made from a parameter description. Double-click resets it.
class ParameterKnob final : public juce::Component {
public:
    ParameterKnob(const engine::ParameterDescription& description, juce::Colour colour);

    void setValue(float value);

    [[nodiscard]] bool isBeingDragged() const { return slider.isMouseButtonDown(); }

    /// Shows a shorter name where the surroundings say what it belongs to. Screen
    /// readers still get the full name.
    void setLabel(const juce::String& text);

    /// Shows which slot a DAW moves the knob with. Negative means none.
    void setAutomationSlot(int slot);

    /// Shows which modulators move the knob, and where it is now.
    void setModulation(const model::KnobModulation& newModulation);

    /// Shows a bar instead of a dial, for places too low to see a dial.
    void setCompact(bool shouldBeCompact);

    [[nodiscard]] float value() const;

    void resized() override;
    void paintOverChildren(juce::Graphics& graphics) override;

    /// Shift+F10 asks for the menu, as in other programs.
    bool keyPressed(const juce::KeyPress& key) override;

    // These come in this order, with at least one change between start and end
    // unless the knob was only clicked.
    std::function<void()> onEditStarted;
    std::function<void(float)> onValueChange;
    std::function<void()> onEditFinished;

    /// Called for a right-click.
    std::function<void()> onMenuRequested;

private:
    /// Leaves right-clicks to the menu instead of turning the knob.
    class Dial final : public juce::Slider {
    public:
        explicit Dial(ParameterKnob& knobToTurn)
            : knob(knobToTurn) {}

        void mouseDown(const juce::MouseEvent& event) override;
        void mouseDrag(const juce::MouseEvent& event) override;
        void mouseUp(const juce::MouseEvent& event) override;

    private:
        ParameterKnob& knob;
    };

    void updateLabel();
    void paintMovement(juce::Graphics& graphics, juce::Rectangle<float> dial);

    juce::String labelText;
    int automationSlot = -1;
    model::KnobModulation modulation;
    bool isCompact = false;
    juce::Label label;
    Dial slider{*this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ParameterKnob)
};

} // namespace valtor::ui
