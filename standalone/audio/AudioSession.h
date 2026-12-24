#pragma once

#include "standalone/audio/SafeDeviceManager.h"
#include "standalone/audio/SafePlayback.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace valtor::standalone {

/// Owns the audio device and plays the processor through it.
///
/// Sound starts off, because a microphone next to speakers would feed back.
class AudioSession {
public:
    AudioSession(juce::AudioProcessor& processorToPlay, juce::PropertiesFile& settingsFile);
    ~AudioSession();
    AudioSession(const AudioSession&) = delete;
    AudioSession& operator=(const AudioSession&) = delete;
    AudioSession(AudioSession&&) = delete;
    AudioSession& operator=(AudioSession&&) = delete;

    [[nodiscard]] juce::AudioDeviceManager& deviceManager() { return devices; }

    [[nodiscard]] SafePlayback& playback() { return safePlayback; }

    /// Problems first, then device, sample rate, buffer size and the delay reported by the driver.
    [[nodiscard]] juce::String statusText() const;

private:
    void openDevice();
    void preferLowLatencyDeviceType();

    juce::AudioProcessor& processor;
    juce::PropertiesFile& settings;
    SafeDeviceManager devices;
    juce::AudioProcessorPlayer player;
    juce::String openError;
    SafePlayback safePlayback;
};

} // namespace valtor::standalone
