#include "standalone/audio/SafePlayback.h"

namespace valtor::standalone {

namespace {

/// Windows names an input "Microphone (Sound Card)". This is the part in brackets.
juce::String soundCardIn(const juce::String& deviceName) {
    return deviceName.fromFirstOccurrenceOf("(", false, false)
        .upToLastOccurrenceOf(")", false, false);
}

} // namespace

bool areSeparateWindowsDevices(const juce::AudioDeviceManager::AudioDeviceSetup& setup) {
    const auto input = soundCardIn(setup.inputDeviceName);
    const auto output = soundCardIn(setup.outputDeviceName);
    return input.isNotEmpty() && output.isNotEmpty() && input != output;
}

SafePlayback::SafePlayback(
    juce::AudioDeviceManager& deviceManager, juce::AudioIODeviceCallback& soundPlayer
)
    : devices(deviceManager)
    , player(soundPlayer)
    , checked(currentChoice()) {
    devices.addAudioCallback(this);
}

SafePlayback::~SafePlayback() {
    devices.removeAudioCallback(this);
    cancelPendingUpdate();
}

void SafePlayback::setSoundOn(bool shouldBeOn) {
    checkNow();
    soundOn = shouldBeOn;
    turnedOffForSafety = false;
    isSilent = !soundOn;
}

void SafePlayback::audioDeviceIOCallbackWithContext(
    const float* const* inputs,
    int numInputs,
    float* const* outputs,
    int numOutputs,
    int numSamples,
    const juce::AudioIODeviceCallbackContext& context
) {
    if (!isSilent) {
        player.audioDeviceIOCallbackWithContext(
            inputs, numInputs, outputs, numOutputs, numSamples, context
        );
        return;
    }
    for (int channel = 0; channel < numOutputs; ++channel) {
        if (outputs[channel] != nullptr) {
            juce::FloatVectorOperations::clear(outputs[channel], numSamples);
        }
    }
}

void SafePlayback::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    isSilent = true;
    player.audioDeviceAboutToStart(device);
    triggerAsyncUpdate();
}

void SafePlayback::audioDeviceStopped() {
    isSilent = true;
    player.audioDeviceStopped();
    triggerAsyncUpdate();
}

void SafePlayback::handleAsyncUpdate() {
    if (currentChoice().type != checked.type) {
        keepDevicesAfterTypeChange();
    }
    const auto choice = currentChoice();
    if (choice != checked) {
        turnedOffForSafety = turnedOffForSafety || soundOn;
        soundOn = false;
        checked = choice;
    }
    isSilent = !soundOn;
    if (onDevicesChecked) {
        onDevicesChecked();
    }
}

SafePlayback::Choice SafePlayback::currentChoice() const {
    const auto setup = devices.getAudioDeviceSetup();
    return {
        .type = devices.getCurrentAudioDeviceType(),
        .input = setup.inputDeviceName,
        .output = setup.outputDeviceName,
    };
}

void SafePlayback::keepDevicesAfterTypeChange() {
    error.clear();
    const auto* type = devices.getCurrentDeviceTypeObject();
    if (type == nullptr) {
        return;
    }
    const auto current = devices.getAudioDeviceSetup();
    auto wanted = current;
    if (type->getDeviceNames(true).contains(checked.input)) {
        wanted.inputDeviceName = checked.input;
    }
    if (type->getDeviceNames(false).contains(checked.output)) {
        wanted.outputDeviceName = checked.output;
    }
    if (wanted != current) {
        // The old values may not suit the other devices. Zero means the default.
        wanted.sampleRate = 0.0;
        wanted.bufferSize = 0;
    }
    // Also repeats a failed start, because JUCE doesn't report why a type failed.
    if (wanted != current || devices.getCurrentAudioDevice() == nullptr) {
        error = devices.setAudioDeviceSetup(wanted, true);
    }
}

} // namespace valtor::standalone
