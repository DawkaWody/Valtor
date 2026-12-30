#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace valtor::standalone {

/// The choice of audio devices, and the way to the help for live output.
class AudioSettingsView final : public juce::Component {
public:
    /// The devices must outlive this object.
    explicit AudioSettingsView(juce::AudioDeviceManager& devices);

    void resized() override;

private:
    juce::AudioDeviceSelectorComponent selector;
    juce::TextButton helpButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioSettingsView)
};

} // namespace valtor::standalone
