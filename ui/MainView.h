#pragma once

#include "engine/analysis/PeakMeter.h"
#include "ui/components/LevelMeter.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace valtor::ui {

/// The main screen. For now it shows the input and output levels.
class MainView : public juce::Component, private juce::Timer {
public:
    MainView(
        juce::AudioProcessorValueTreeState& parameters,
        engine::PeakMeter& inputPeakMeter,
        engine::PeakMeter& outputPeakMeter
    );

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    /// A labelled knob with a level meter beside it.
    struct LevelControl {
        juce::Label label;
        juce::Slider knob;
        LevelMeter meter;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override;
    void addControl(
        LevelControl& control,
        const juce::String& name,
        juce::AudioProcessorValueTreeState& parameters,
        const juce::String& parameterId
    );
    static void layOut(LevelControl& control, juce::Rectangle<int> area);

    engine::PeakMeter& inputPeak;
    engine::PeakMeter& outputPeak;
    LevelControl input;
    LevelControl output;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainView)
};

} // namespace valtor::ui
