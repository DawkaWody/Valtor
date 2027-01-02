#include "ui/units/ParameterChoice.h"

#include "ui/units/CategoryStyle.h"

namespace valtor::ui {

namespace {

constexpr int labelHeight = 22;
constexpr int menuHeight = 24;
constexpr float smallestTextScale = 0.7F;

} // namespace

ParameterChoice::ParameterChoice(const engine::ParameterDescription& description)
    : labelText(translated(description.name)) {
    label.setText(labelText, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    label.setMinimumHorizontalScale(smallestTextScale);

    menu.setTitle(labelText);
    for (const auto& choice : description.choices) {
        menu.addItem(translated(choice), menu.getNumItems() + 1); // JUCE ids start at 1.
    }
    menu.setTooltip(
        TRANS("Originally:") + " " + menu.getItemText(juce::roundToInt(description.defaultValue))
    );
    menu.onChange = [this] {
        if (onChosen) {
            onChosen(value());
        }
    };
    addAndMakeVisible(label);
    addAndMakeVisible(menu);
}

void ParameterChoice::setValue(float value) {
    menu.setSelectedItemIndex(juce::roundToInt(value), juce::dontSendNotification);
}

float ParameterChoice::value() const {
    return static_cast<float>(menu.getSelectedItemIndex());
}

void ParameterChoice::setAutomationSlot(int slot) {
    label.setText(
        slot < 0 ? labelText : labelText + " [" + juce::String{slot + 1} + "]",
        juce::dontSendNotification
    );
}

juce::StringArray ParameterChoice::choices() const {
    juce::StringArray texts;
    for (int i = 0; i < menu.getNumItems(); ++i) {
        texts.add(menu.getItemText(i));
    }
    return texts;
}

void ParameterChoice::resized() {
    auto area = getLocalBounds();
    area = area.withSizeKeepingCentre(
        area.getWidth(), juce::jmin(area.getHeight(), labelHeight + menuHeight)
    );
    label.setBounds(area.removeFromTop(labelHeight));
    menu.setBounds(area.reduced(2, 0));
}

} // namespace valtor::ui
