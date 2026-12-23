#include "standalone/audio/AudioSession.h"

namespace valtor::standalone {

namespace {

constexpr auto deviceSettingsKey = "audioDevice";
constexpr int numInputChannels = 1;
constexpr int numOutputChannels = 2;

#if JUCE_WINDOWS
constexpr auto preferredDeviceType = "ASIO";
#else
constexpr auto preferredDeviceType = "JACK";
#endif

} // namespace

AudioSession::AudioSession(
    juce::AudioProcessor& processorToPlay, juce::PropertiesFile& settingsFile
)
    : processor(processorToPlay)
    , settings(settingsFile) {
    openDevice();
    devices.addAudioCallback(&player);
}

AudioSession::~AudioSession() {
    settings.setValue(deviceSettingsKey, devices.createStateXml().get());
    devices.removeAudioCallback(&player);
    player.setProcessor(nullptr);
}

void AudioSession::openDevice() {
    const auto savedDevice = settings.getXmlValue(deviceSettingsKey);
    if (savedDevice == nullptr) {
        preferLowLatencyDeviceType();
    }
    openError = devices.initialise(numInputChannels, numOutputChannels, savedDevice.get(), true);
}

void AudioSession::preferLowLatencyDeviceType() {
    for (const auto* type : devices.getAvailableDeviceTypes()) {
        if (type->getTypeName() == preferredDeviceType && !type->getDeviceNames().isEmpty()) {
            devices.setCurrentAudioDeviceType(preferredDeviceType, true);
        }
    }
}

void AudioSession::setSoundOn(bool shouldBeOn) {
    player.setProcessor(shouldBeOn ? &processor : nullptr);
}

juce::String AudioSession::statusText() const {
    auto* device = devices.getCurrentAudioDevice();
    if (device == nullptr) {
        return openError.isNotEmpty() ? openError : TRANS("No audio device");
    }

    const double sampleRate = device->getCurrentSampleRate();
    const int delaySamples = device->getInputLatencyInSamples() +
                             device->getOutputLatencyInSamples() + processor.getLatencySamples();
    const double delayMs = sampleRate > 0.0 ? 1000.0 * delaySamples / sampleRate : 0.0;
    return device->getTypeName() + "  |  " + device->getName() + "  |  " +
           juce::String(juce::roundToInt(sampleRate)) + " Hz  |  " +
           juce::String(device->getCurrentBufferSizeSamples()) + " " + TRANS("samples") + "  |  " +
           juce::String(delayMs, 1) + " ms " + TRANS("reported delay");
}

} // namespace valtor::standalone
