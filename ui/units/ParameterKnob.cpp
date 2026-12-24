#include "ui/units/ParameterKnob.h"

#include "engine/core/ParameterPosition.h"
#include "ui/units/CategoryStyle.h"

#include <cmath>

namespace valtor::ui {

namespace {

constexpr int labelHeight = 22;
constexpr int valueWidth = 90;
constexpr int valueHeight = 22;

juce::NormalisableRange<double> rangeFor(const engine::ParameterDescription& description) {
    return {
        description.minimum,
        description.maximum,
        [&description](double, double, double position) {
            return engine::valueAtPosition(description, static_cast<float>(position));
        },
        [&description](double, double, double value) {
            return engine::positionOfValue(description, static_cast<float>(value));
        },
    };
}

/// Large values need no decimals, small ones do.
juce::String textFor(double value) {
    constexpr double wholeNumbersFrom = 100.0;
    if (std::abs(value) >= wholeNumbersFrom) {
        return juce::String{juce::roundToInt(value)};
    }
    return juce::String{value, value < 1.0 && value > 0.0 ? 2 : 1};
}

} // namespace

ParameterKnob::ParameterKnob(const engine::ParameterDescription& description, juce::Colour colour) {
    const auto name = translated(description.name);
    label.setText(name, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    label.setMinimumHorizontalScale(0.7F);

    slider.setTitle(name);
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, valueWidth, valueHeight);
    slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
    slider.setNormalisableRange(rangeFor(description));
    slider.textFromValueFunction = textFor;
    slider.setTextValueSuffix(
        description.unitOfMeasure.empty() ? juce::String{}
                                          : " " + translated(description.unitOfMeasure)
    );
    slider.setDoubleClickReturnValue(true, description.defaultValue);
    slider.updateText();
    slider.onValueChange = [this] {
        // A typed, scrolled or reset value comes without a drag around it.
        const bool isDragged = slider.isMouseButtonDown();
        if (!isDragged && onEditStarted) {
            onEditStarted();
        }
        if (onValueChange) {
            onValueChange(value());
        }
        if (!isDragged && onEditFinished) {
            onEditFinished();
        }
    };
    slider.onDragStart = [this] {
        if (onEditStarted) {
            onEditStarted();
        }
    };
    slider.onDragEnd = [this] {
        if (onEditFinished) {
            onEditFinished();
        }
    };

    addAndMakeVisible(label);
    addAndMakeVisible(slider);
}

void ParameterKnob::setAutomationSlot(int slot) {
    const auto name = slider.getTitle();
    label.setText(
        slot < 0 ? name : name + " [" + juce::String{slot + 1} + "]", juce::dontSendNotification
    );
}

void ParameterKnob::setValue(float value) {
    slider.setValue(value, juce::dontSendNotification);
}

float ParameterKnob::value() const {
    return static_cast<float>(slider.getValue());
}

void ParameterKnob::resized() {
    auto area = getLocalBounds();
    label.setBounds(area.removeFromTop(labelHeight));
    slider.setBounds(area);
}

} // namespace valtor::ui
