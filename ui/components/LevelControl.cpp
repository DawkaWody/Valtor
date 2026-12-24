#include "ui/components/LevelControl.h"

namespace valtor::ui {

namespace {

constexpr int labelHeight = 20;
constexpr int meterWidth = 8;
constexpr int valueWidth = 70;
constexpr int valueHeight = 20;

juce::Slider& styled(juce::Slider& slider, const juce::String& name) {
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, valueWidth, valueHeight);
    slider.setTextValueSuffix(" dB");
    slider.setTitle(name);
    return slider;
}

} // namespace

LevelControl::LevelControl(
    const juce::String& name,
    juce::AudioProcessorValueTreeState& parameters,
    const juce::String& parameterId,
    engine::PeakMeter& meterToShow
)
    : peak(meterToShow)
    , attachment(parameters, parameterId, styled(knob, name)) {
    label.setText(name, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(label);
    addAndMakeVisible(knob);
    addAndMakeVisible(meter);
}

void LevelControl::resized() {
    auto area = getLocalBounds();
    meter.setBounds(area.removeFromRight(meterWidth));
    label.setBounds(area.removeFromTop(labelHeight));
    knob.setBounds(area);
}

} // namespace valtor::ui
