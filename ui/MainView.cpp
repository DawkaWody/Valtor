#include "ui/MainView.h"

#include "model/rig/ParameterIds.h"
#include "ui/theme/Colours.h"

namespace valtor::ui {

namespace {

constexpr int margin = 16;
constexpr int labelHeight = 24;
constexpr int meterWidth = 12;
constexpr int valueWidth = 90;
constexpr int valueHeight = 24;
constexpr int maximumControlSize = 300;
constexpr int meterUpdatesPerSecond = 30;

} // namespace

MainView::MainView(
    juce::AudioProcessorValueTreeState& parameters,
    engine::PeakMeter& inputPeakMeter,
    engine::PeakMeter& outputPeakMeter
)
    : inputPeak(inputPeakMeter)
    , outputPeak(outputPeakMeter) {
    addControl(input, TRANS("Input"), parameters, model::parameter_ids::inputLevel);
    addControl(output, TRANS("Output"), parameters, model::parameter_ids::outputLevel);
    startTimerHz(meterUpdatesPerSecond);
}

void MainView::addControl(
    LevelControl& control,
    const juce::String& name,
    juce::AudioProcessorValueTreeState& parameters,
    const juce::String& parameterId
) {
    control.label.setText(name, juce::dontSendNotification);
    control.label.setJustificationType(juce::Justification::centred);
    control.knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    control.knob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, valueWidth, valueHeight);
    control.knob.setTitle(name);
    addAndMakeVisible(control.label);
    addAndMakeVisible(control.knob);
    addAndMakeVisible(control.meter);
    control.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        parameters, parameterId, control.knob
    );
}

void MainView::paint(juce::Graphics& graphics) {
    graphics.fillAll(colours::background);
}

void MainView::resized() {
    auto area = getLocalBounds().reduced(margin);
    layOut(input, area.removeFromLeft(area.getWidth() / 2).reduced(margin));
    layOut(output, area.reduced(margin));
}

void MainView::layOut(LevelControl& control, juce::Rectangle<int> area) {
    area = area.withSizeKeepingCentre(
        juce::jmin(area.getWidth(), maximumControlSize),
        juce::jmin(area.getHeight(), maximumControlSize)
    );
    control.label.setBounds(area.removeFromTop(labelHeight));
    control.meter.setBounds(area.removeFromRight(meterWidth));
    control.knob.setBounds(area);
}

void MainView::timerCallback() {
    input.meter.update(inputPeak.takePeak());
    output.meter.update(outputPeak.takePeak());
}

} // namespace valtor::ui
