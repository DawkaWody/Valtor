#pragma once

#include "engine/core/UnitDescription.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace valtor::ui {

/// A labelled list made from a parameter description with named values. The arrow keys
/// change it, and Return opens it.
class ParameterChoice final : public juce::Component {
public:
    explicit ParameterChoice(const engine::ParameterDescription& description);

    void setValue(float value);

    [[nodiscard]] float value() const;

    /// Shows which slot a DAW moves the list with. Negative means none.
    void setAutomationSlot(int slot);

    /// The texts in the list, from top to bottom.
    [[nodiscard]] juce::StringArray choices() const;

    void resized() override;

    /// Called with the new value when the user has chosen.
    std::function<void(float)> onChosen;

private:
    juce::String labelText;
    juce::Label label;
    juce::ComboBox menu;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ParameterChoice)
};

} // namespace valtor::ui
