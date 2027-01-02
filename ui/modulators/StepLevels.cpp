#include "ui/modulators/StepLevels.h"

#include "ui/theme/Colours.h"

namespace valtor::ui {

namespace {

constexpr int gap = 2;
constexpr double highestLevel = 100.0;
constexpr float barOpacity = 0.6F;

} // namespace

StepLevels::StepLevels() {
    for (int step = 0; step < engine::maximumSequencerSteps; ++step) {
        auto& slider = bar(step);
        slider.setSliderStyle(juce::Slider::LinearBarVertical);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        slider.setRange(-highestLevel, highestLevel, 1.0);
        slider.setDoubleClickReturnValue(true, 0.0);
        slider.setTitle(TRANS("Step") + " " + juce::String{step + 1});
        slider.setTextValueSuffix(" %");
        slider.setPopupDisplayEnabled(true, true, this);
        slider.setColour(juce::Slider::trackColourId, colours::accent.withAlpha(barOpacity));
        slider.setColour(juce::Slider::backgroundColourId, colours::background);
        slider.setWantsKeyboardFocus(true);
        slider.setHasFocusOutline(true);
        slider.onValueChange = [this, step, &slider] {
            if (onChanged) {
                onChanged(step, static_cast<float>(slider.getValue()));
            }
            if (!slider.isMouseButtonDown() && onEditFinished) {
                onEditFinished();
            }
        };
        slider.onDragEnd = [this] {
            if (onEditFinished) {
                onEditFinished();
            }
        };
        addChildComponent(slider);
    }
}

void StepLevels::setLevels(std::span<const float> levels) {
    for (std::size_t step = 0; step < bars.size(); ++step) {
        auto& slider = bars[step];
        slider.setVisible(step < levels.size());
        if (step < levels.size() && !slider.isMouseButtonDown()) {
            slider.setValue(levels[step], juce::dontSendNotification);
        }
    }
    if (const int count = static_cast<int>(levels.size()); count != numSteps) {
        numSteps = count;
        resized();
    }
}

void StepLevels::resized() {
    auto area = getLocalBounds();
    for (int step = 0; step < numSteps; ++step) {
        bar(step).setBounds(
            area.removeFromLeft(area.getWidth() / (numSteps - step)).withTrimmedRight(gap)
        );
    }
}

} // namespace valtor::ui
