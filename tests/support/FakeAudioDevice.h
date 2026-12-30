#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

namespace valtor::tests {

/// Announces a sample rate and buffer size, and never plays by itself.
class FakeAudioDevice final : public juce::AudioIODevice {
public:
    explicit FakeAudioDevice(double rate = 48000.0, int blockSize = 64)
        : AudioIODevice("Fake", "Fake")
        , sampleRate(rate)
        , bufferSize(blockSize) {}

    juce::StringArray getOutputChannelNames() override { return {"Left", "Right"}; }

    juce::StringArray getInputChannelNames() override { return {"Input"}; }

    juce::Array<double> getAvailableSampleRates() override { return {sampleRate}; }

    juce::Array<int> getAvailableBufferSizes() override { return {bufferSize}; }

    int getDefaultBufferSize() override { return bufferSize; }

    juce::String open(const juce::BigInteger&, const juce::BigInteger&, double, int) override {
        return {};
    }

    void close() override {}

    bool isOpen() override { return true; }

    void start(juce::AudioIODeviceCallback* /*callback*/) override {}

    void stop() override {}

    bool isPlaying() override { return false; }

    juce::String getLastError() override { return {}; }

    int getCurrentBufferSizeSamples() override { return bufferSize; }

    double getCurrentSampleRate() override { return sampleRate; }

    int getCurrentBitDepth() override { return 32; }

    [[nodiscard]] juce::BigInteger getActiveOutputChannels() const override { return 3; }

    [[nodiscard]] juce::BigInteger getActiveInputChannels() const override { return 1; }

    int getOutputLatencyInSamples() override { return 0; }

    int getInputLatencyInSamples() override { return 0; }

private:
    double sampleRate;
    int bufferSize;
};

} // namespace valtor::tests
