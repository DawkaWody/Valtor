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
    juce::AudioProcessor& processorToPlay,
    juce::PropertiesFile& settingsFile,
    std::vector<AudioTool*> tools
)
    : processor(processorToPlay)
    , settings(settingsFile)
    , toolChain(player, std::move(tools))
    , safePlayback(devices, toolChain) {
    player.setProcessor(&processor);
    openDevice();
    // The devices from the start are the user's own choice, not a change.
    safePlayback.checkNow();
}

AudioSession::~AudioSession() {
    settings.setValue(deviceSettingsKey, devices.createStateXml().get());
    devices.removeAudioCallback(&safePlayback);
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

juce::String AudioSession::statusText() const {
    auto* device = devices.getCurrentAudioDevice();
    if (device == nullptr) {
        const auto& error = safePlayback.typeChangeError();
        const auto& reason = error.isNotEmpty() ? error : openError;
        return reason.isNotEmpty() ? reason : TRANS("No audio device");
    }

    juce::String notice;
    if (safePlayback.wasTurnedOffForSafety()) {
        notice = TRANS("Sound turned off: the audio device changed") + "  |  ";
    } else if (areSeparateWindowsDevices(devices.getAudioDeviceSetup())) {
        notice = TRANS("Separate input and output devices may crackle") + "  |  ";
    }

    const double sampleRate = device->getCurrentSampleRate();
    const int delaySamples = device->getInputLatencyInSamples() +
                             device->getOutputLatencyInSamples() + processor.getLatencySamples();
    const double delayMs = sampleRate > 0.0 ? 1000.0 * delaySamples / sampleRate : 0.0;
    return notice + device->getTypeName() + "  |  " + device->getName() + "  |  " +
           juce::String(juce::roundToInt(sampleRate)) + " Hz  |  " +
           juce::String(device->getCurrentBufferSizeSamples()) + " " + TRANS("samples") + "  |  " +
           juce::String(delayMs, 1) + " ms " + TRANS("reported delay");
}

} // namespace valtor::standalone
