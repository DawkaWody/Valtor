#pragma once

#include "ui/units/ParameterChoice.h"
#include "ui/units/ParameterEdits.h"
#include "ui/units/ParameterKnob.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace valtor::ui {

/// The knobs and lists of a unit. If it has several components to choose, they get a page
/// of their own behind the front panel.
class ControlPages final : public juce::Component {
public:
    enum class Page : std::uint8_t { frontPanel, components };

    /// Only shows the parameters at the given positions.
    ControlPages(
        ParameterEdits parameterEdits,
        const model::UnitInfo& unit,
        std::span<const int> shownParameters,
        juce::Colour colour
    );

    void setValues(std::span<const float> values);

    /// Shows which modulators move the knobs, and where they are now.
    void setModulation(std::span<const model::KnobModulation> modulation);

    void showPage(Page newPage);

    [[nodiscard]] Page page() const { return shownPage; }

    [[nodiscard]] bool hasPages() const { return hasComponentPage; }

    void resized() override;

    /// Called when the user wants to save the unit. Without it, there is no button.
    void setSaveAction(std::function<void()> action);

private:
    /// Has either a knob or a choice.
    struct Control {
        int index;
        Page page;
        std::unique_ptr<ParameterKnob> knob;
        std::unique_ptr<ParameterChoice> choice;

        [[nodiscard]] juce::Component& component() const {
            return knob != nullptr ? static_cast<juce::Component&>(*knob) : *choice;
        }
    };

    void addControl(int index, juce::Colour colour);
    [[nodiscard]] std::unique_ptr<ParameterKnob> makeKnob(int index, juce::Colour colour);
    [[nodiscard]] std::unique_ptr<ParameterChoice> makeChoice(int index);
    [[nodiscard]] std::vector<const Control*> controlsOn(Page page) const;
    void layOutFrontPanel(juce::Rectangle<int> area);
    void layOutComponents(juce::Rectangle<int> area);

    ParameterEdits edits;
    bool hasComponentPage = false;
    Page shownPage = Page::frontPanel;
    juce::TextButton frontPanelButton;
    juce::TextButton componentsButton;
    juce::TextButton saveButton;
    std::vector<Control> controls;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlPages)
};

} // namespace valtor::ui
