#pragma once

#include "engine/analysis/PeakMeter.h"
#include "ui/components/LevelMeter.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace valtor::ui {

/// A labelled level knob with its meter, tied to a plugin parameter.
class LevelControl final : public juce::Component {
public:
    LevelControl(
        const juce::String& name,
        juce::AudioProcessorValueTreeState& parameters,
        const juce::String& parameterId,
        engine::PeakMeter& meterToShow
    );

    void updateMeter() { meter.update(peak.takePeak()); }

    void resized() override;

private:
    engine::PeakMeter& peak;
    juce::Label label;
    juce::Slider knob;
    LevelMeter meter;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LevelControl)
};

} // namespace valtor::ui
