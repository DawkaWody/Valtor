#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <atomic>
#include <functional>

namespace valtor::standalone {

/// Whether a Windows input and output belong to different sound cards. Those
/// run on separate clocks, which can crackle.
[[nodiscard]] bool
areSeparateWindowsDevices(const juce::AudioDeviceManager::AudioDeviceSetup& setup);

/// Stands between the audio device and the player, and keeps device changes safe.
///
/// JUCE picks the system's default devices when the audio type changes. That can
/// connect a microphone to loudspeakers and howl. So every started device is
/// silent until its choice has been checked, a new choice turns the sound off,
/// and the chosen devices are kept when only the type changes.
class SafePlayback final : public juce::AudioIODeviceCallback, private juce::AsyncUpdater {
public:
    /// Both must outlive this object.
    SafePlayback(juce::AudioDeviceManager& deviceManager, juce::AudioIODeviceCallback& soundPlayer);
    ~SafePlayback() override;
    SafePlayback(const SafePlayback&) = delete;
    SafePlayback& operator=(const SafePlayback&) = delete;
    SafePlayback(SafePlayback&&) = delete;
    SafePlayback& operator=(SafePlayback&&) = delete;

    void setSoundOn(bool shouldBeOn);

    [[nodiscard]] bool isSoundOn() const { return soundOn; }

    /// Whether a device change turned the sound off, until it is turned on again.
    [[nodiscard]] bool wasTurnedOffForSafety() const { return turnedOffForSafety; }

    /// Why the last change of audio type failed, or empty.
    [[nodiscard]] const juce::String& typeChangeError() const { return error; }

    /// Called on the interface thread after a device change was checked.
    std::function<void()> onDevicesChecked;

    /// Runs a waiting check now instead of on the next message.
    void checkNow() { handleUpdateNowIfNeeded(); }

    void audioDeviceIOCallbackWithContext(
        const float* const* inputs,
        int numInputs,
        float* const* outputs,
        int numOutputs,
        int numSamples,
        const juce::AudioIODeviceCallbackContext& context
    ) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

private:
    struct Choice {
        juce::String type;
        juce::String input;
        juce::String output;

        bool operator==(const Choice&) const = default;
    };

    void handleAsyncUpdate() override;
    [[nodiscard]] Choice currentChoice() const;
    void keepDevicesAfterTypeChange();

    juce::AudioDeviceManager& devices;
    juce::AudioIODeviceCallback& player;
    Choice checked;
    juce::String error;
    bool soundOn = false;
    bool turnedOffForSafety = false;
    std::atomic<bool> isSilent{true};
};

} // namespace valtor::standalone
