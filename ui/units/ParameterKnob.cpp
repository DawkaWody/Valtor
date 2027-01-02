#include "ui/units/ParameterKnob.h"

#include "engine/core/ParameterPosition.h"
#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"

#include <algorithm>
#include <cmath>

namespace valtor::ui {

namespace {

constexpr int labelHeight = 22;
constexpr int valueWidth = 90;
constexpr int valueHeight = 22;
constexpr int barHeight = 24;
constexpr float barOpacity = 0.5F;
constexpr float movementWidth = 3.0F;
constexpr float markerSize = 8.0F;
/// The space that JUCE leaves around the arc of a dial. The movement goes there.
constexpr float dialMargin = 10.0F;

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
    setLabel(name);
    label.setJustificationType(juce::Justification::centred);
    label.setMinimumHorizontalScale(0.7F);

    slider.setTitle(name);
    slider.setWantsKeyboardFocus(true);
    slider.setHasFocusOutline(true);
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, valueWidth, valueHeight);
    slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
    slider.setColour(juce::Slider::trackColourId, colour.withAlpha(barOpacity));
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
    automationSlot = slot;
    updateLabel();
}

void ParameterKnob::setLabel(const juce::String& text) {
    labelText = text;
    updateLabel();
}

void ParameterKnob::updateLabel() {
    auto text = labelText;
    if (automationSlot >= 0) {
        text << " [" << automationSlot + 1 << "]";
    }
    juce::String modulators;
    for (std::size_t i = 0; i < modulation.amounts.size(); ++i) {
        if (modulation.amounts.at(i)) {
            modulators << " ~" << static_cast<int>(i) + 1;
        }
    }
    label.setText(text + modulators, juce::dontSendNotification);
    slider.setDescription(
        modulators.isEmpty() ? juce::String{} : TRANS("Moved by modulator") + modulators
    );
}

void ParameterKnob::setModulation(const model::KnobModulation& newModulation) {
    const bool hasMoved =
        newModulation.isModulated() && newModulation.position != modulation.position;
    const bool hasChanged = newModulation.amounts != modulation.amounts;
    modulation = newModulation;
    if (hasChanged) {
        updateLabel();
    }
    if (hasMoved || hasChanged) {
        repaint();
    }
}

void ParameterKnob::setValue(float value) {
    slider.setValue(value, juce::dontSendNotification);
}

float ParameterKnob::value() const {
    return static_cast<float>(slider.getValue());
}

void ParameterKnob::setCompact(bool shouldBeCompact) {
    if (shouldBeCompact == isCompact) {
        return;
    }
    isCompact = shouldBeCompact;
    slider.setSliderStyle(
        isCompact ? juce::Slider::LinearBar : juce::Slider::RotaryHorizontalVerticalDrag
    );
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, valueWidth, valueHeight);
    resized();
}

void ParameterKnob::resized() {
    auto area = getLocalBounds();
    if (isCompact) {
        area = area.withSizeKeepingCentre(area.getWidth(), labelHeight + barHeight);
        label.setBounds(area.removeFromTop(labelHeight));
        slider.setBounds(area.reduced(2, 0));
        return;
    }
    label.setBounds(area.removeFromTop(labelHeight));
    slider.setBounds(area);
}

/// Draws the way from where the knob was set to where a modulator has moved it.
void ParameterKnob::paintOverChildren(juce::Graphics& graphics) {
    if (!modulation.isModulated()) {
        return;
    }
    const auto dial = slider.getLookAndFeel().getSliderLayout(slider).sliderBounds.toFloat() +
                      slider.getPosition().toFloat();
    graphics.setColour(colours::modulation);
    if (isCompact) {
        const float x = dial.getX() + modulation.position * dial.getWidth();
        graphics.fillRect(
            juce::Rectangle<float>{movementWidth, dial.getHeight()}.withCentre(
                {x, dial.getCentreY()}
            )
        );
        return;
    }
    paintMovement(graphics, dial);
}

void ParameterKnob::paintMovement(juce::Graphics& graphics, juce::Rectangle<float> dial) {
    const auto centre = dial.getCentre();
    const float radius = std::min(dial.getWidth(), dial.getHeight()) / 2.0F - dialMargin / 2.0F;
    const auto range = slider.getRotaryParameters();
    const auto angleAt = [&range](float position) {
        return std::lerp(range.startAngleRadians, range.endAngleRadians, position);
    };
    const float set =
        angleAt(static_cast<float>(slider.valueToProportionOfLength(slider.getValue())));
    const float now = angleAt(modulation.position);

    juce::Path way;
    way.addCentredArc(centre.x, centre.y, radius, radius, 0.0F, set, now, true);
    graphics.strokePath(way, juce::PathStrokeType{movementWidth});
    graphics.fillEllipse(
        juce::Rectangle<float>{markerSize, markerSize}.withCentre(
            centre.getPointOnCircumference(radius, now)
        )
    );
}

bool ParameterKnob::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress{juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0} &&
        onMenuRequested) {
        onMenuRequested();
        return true;
    }
    return false;
}

void ParameterKnob::Dial::mouseDown(const juce::MouseEvent& event) {
    if (!event.mods.isPopupMenu()) {
        Slider::mouseDown(event);
    } else if (knob.onMenuRequested) {
        knob.onMenuRequested();
    }
}

void ParameterKnob::Dial::mouseDrag(const juce::MouseEvent& event) {
    if (!event.mods.isPopupMenu()) {
        Slider::mouseDrag(event);
    }
}

void ParameterKnob::Dial::mouseUp(const juce::MouseEvent& event) {
    if (!event.mods.isPopupMenu()) {
        Slider::mouseUp(event);
    }
}

} // namespace valtor::ui
