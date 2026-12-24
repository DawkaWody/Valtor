#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

namespace valtor::standalone {

/// Offers every audio type except those known to make dangerous noise.
class SafeDeviceManager final : public juce::AudioDeviceManager {
public:
    void createAudioDeviceTypes(juce::OwnedArray<juce::AudioIODeviceType>& types) override;
};

} // namespace valtor::standalone
