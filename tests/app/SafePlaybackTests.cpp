#include "standalone/audio/SafePlayback.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <utility>

using valtor::standalone::areSeparateWindowsDevices;
using valtor::standalone::SafePlayback;

namespace {

constexpr auto microphone = "Built-in microphone";
constexpr auto guitar = "Guitar interface";
constexpr auto speakers = "Speakers";
constexpr auto headphones = "Headphones";
constexpr auto normalType = "Normal";
constexpr auto fastType = "Fast";
constexpr auto brokenType = "Broken";

class FakeDevice final : public juce::AudioIODevice {
public:
    FakeDevice(const juce::String& type, bool canOpen)
        : AudioIODevice("Fake", type)
        , works(canOpen) {}

    juce::StringArray getOutputChannelNames() override { return {"Left", "Right"}; }

    juce::StringArray getInputChannelNames() override { return {"Input"}; }

    juce::Array<double> getAvailableSampleRates() override { return {48000.0}; }

    juce::Array<int> getAvailableBufferSizes() override { return {64}; }

    int getDefaultBufferSize() override { return 64; }

    juce::String open(const juce::BigInteger&, const juce::BigInteger&, double, int) override {
        isOpened = works;
        return works ? "" : "Device is in use";
    }

    void close() override { isOpened = false; }

    bool isOpen() override { return isOpened; }

    void start(juce::AudioIODeviceCallback* newCallback) override {
        callback = newCallback;
        callback->audioDeviceAboutToStart(this);
    }

    void stop() override {
        if (auto* stopped = std::exchange(callback, nullptr)) {
            stopped->audioDeviceStopped();
        }
    }

    bool isPlaying() override { return callback != nullptr; }

    juce::String getLastError() override { return {}; }

    int getCurrentBufferSizeSamples() override { return 64; }

    double getCurrentSampleRate() override { return 48000.0; }

    int getCurrentBitDepth() override { return 16; }

    [[nodiscard]] juce::BigInteger getActiveOutputChannels() const override { return 3; }

    [[nodiscard]] juce::BigInteger getActiveInputChannels() const override { return 1; }

    int getOutputLatencyInSamples() override { return 0; }

    int getInputLatencyInSamples() override { return 0; }

private:
    bool works;
    bool isOpened = false;
    juce::AudioIODeviceCallback* callback = nullptr;
};

/// Like Windows, the first device of each kind is the default.
class FakeType final : public juce::AudioIODeviceType {
public:
    explicit FakeType(const juce::String& name)
        : AudioIODeviceType(name) {}

    void scanForDevices() override {}

    [[nodiscard]] juce::StringArray getDeviceNames(bool wantInputs) const override {
        return wantInputs ? juce::StringArray{microphone, guitar}
                          : juce::StringArray{speakers, headphones};
    }

    [[nodiscard]] int getDefaultDeviceIndex(bool) const override { return 0; }

    [[nodiscard]] int getIndexOfDevice(juce::AudioIODevice*, bool) const override { return 0; }

    [[nodiscard]] bool hasSeparateInputsAndOutputs() const override { return true; }

    juce::AudioIODevice* createDevice(const juce::String&, const juce::String&) override {
        return new FakeDevice{getTypeName(), getTypeName() != brokenType};
    }
};

class FakeDeviceManager final : public juce::AudioDeviceManager {
public:
    void createAudioDeviceTypes(juce::OwnedArray<juce::AudioIODeviceType>& types) override {
        types.add(new FakeType{normalType});
        types.add(new FakeType{fastType});
        types.add(new FakeType{brokenType});
    }
};

class LoudPlayer final : public juce::AudioIODeviceCallback {
public:
    void audioDeviceIOCallbackWithContext(
        const float* const*,
        int,
        float* const* outputs,
        int numOutputs,
        int numSamples,
        const juce::AudioIODeviceCallbackContext&
    ) override {
        for (int channel = 0; channel < numOutputs; ++channel) {
            juce::FloatVectorOperations::fill(outputs[channel], 1.0F, numSamples);
        }
    }

    void audioDeviceAboutToStart(juce::AudioIODevice*) override {}

    void audioDeviceStopped() override {}
};

/// A guitar is playing through headphones.
struct PlayingSession {
    PlayingSession() {
        devices.initialiseWithDefaultDevices(1, 2);
        auto setup = devices.getAudioDeviceSetup();
        setup.inputDeviceName = guitar;
        setup.outputDeviceName = headphones;
        devices.setAudioDeviceSetup(setup, true);
        playback.checkNow();
        playback.setSoundOn(true);
    }

    [[nodiscard]] bool isAudible() {
        std::array<float, 64> left{};
        std::array<float, 64> right{};
        left.fill(0.5F);
        right.fill(0.5F);
        const std::array<float*, 2> outputs{left.data(), right.data()};
        playback.audioDeviceIOCallbackWithContext(nullptr, 0, outputs.data(), 2, 64, {});
        return left[10] != 0.0F || right[10] != 0.0F;
    }

    FakeDeviceManager devices;
    LoudPlayer player;
    SafePlayback playback{devices, player};
};

} // namespace

TEST_CASE("Changing the audio type is silent at once and turns the sound off", "[app][audio]") {
    PlayingSession session;
    REQUIRE(session.isAudible());

    session.devices.setCurrentAudioDeviceType(fastType, true);
    CHECK_FALSE(session.isAudible());

    session.playback.checkNow();
    CHECK_FALSE(session.isAudible());
    CHECK_FALSE(session.playback.isSoundOn());
    CHECK(session.playback.wasTurnedOffForSafety());
}

TEST_CASE("Changing the audio type keeps the chosen devices", "[app][audio]") {
    PlayingSession session;

    session.devices.setCurrentAudioDeviceType(fastType, true);
    session.playback.checkNow();

    const auto setup = session.devices.getAudioDeviceSetup();
    CHECK(session.devices.getCurrentAudioDeviceType() == fastType);
    CHECK(setup.inputDeviceName == guitar);
    CHECK(setup.outputDeviceName == headphones);
}

TEST_CASE("Choosing another input turns the sound off", "[app][audio]") {
    PlayingSession session;
    auto setup = session.devices.getAudioDeviceSetup();
    setup.inputDeviceName = microphone;

    session.devices.setAudioDeviceSetup(setup, true);
    CHECK_FALSE(session.isAudible());
    session.playback.checkNow();

    CHECK_FALSE(session.isAudible());
}

TEST_CASE("Sound continues when the same devices restart", "[app][audio]") {
    PlayingSession session;

    session.devices.closeAudioDevice();
    session.devices.restartLastAudioDevice();
    session.playback.checkNow();

    CHECK(session.isAudible());
}

TEST_CASE("A type that cannot start says why", "[app][audio]") {
    PlayingSession session;

    session.devices.setCurrentAudioDeviceType(brokenType, true);
    session.playback.checkNow();

    CHECK(session.playback.typeChangeError() == "Device is in use");
    CHECK_FALSE(session.playback.isSoundOn());
}

TEST_CASE("Separate sound cards are recognised by their Windows names", "[app][audio]") {
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    setup.inputDeviceName = "Microphone (USB Audio CODEC)";

    setup.outputDeviceName = "Speakers (Realtek(R) Audio)";
    CHECK(areSeparateWindowsDevices(setup));
    setup.outputDeviceName = "Speakers (USB Audio CODEC)";
    CHECK_FALSE(areSeparateWindowsDevices(setup));
    setup.outputDeviceName = "Built-in Audio Analog Stereo";
    CHECK_FALSE(areSeparateWindowsDevices(setup));
}
