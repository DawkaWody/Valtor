#include "standalone/audio/AudioToolChain.h"
#include "tests/support/FakeAudioDevice.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <vector>

using valtor::engine::AudioBlock;
using valtor::standalone::AudioTool;
using valtor::standalone::AudioToolChain;
using valtor::tests::FakeAudioDevice;

namespace {

/// Plays its input twice as loud on every output.
class DoublingRig final : public juce::AudioIODeviceCallback {
public:
    void audioDeviceIOCallbackWithContext(
        const float* const* inputs,
        int /*numInputs*/,
        float* const* outputs,
        int numOutputs,
        int numSamples,
        const juce::AudioIODeviceCallbackContext& /*context*/
    ) override {
        for (int channel = 0; channel < numOutputs; ++channel) {
            for (int i = 0; i < numSamples; ++i) {
                outputs[channel][i] = 2.0F * inputs[0][i];
            }
        }
    }

    void audioDeviceAboutToStart(juce::AudioIODevice* /*device*/) override {}

    void audioDeviceStopped() override {}
};

/// Adds one before the rig and ten after it.
class AddingTool final : public AudioTool {
public:
    void prepare(double /*sampleRate*/, int maximumBlockSize) override {
        largestAllowed = maximumBlockSize;
    }

    void beforeRig(std::span<float> guitar) noexcept override {
        isTooLong = isTooLong || std::ssize(guitar) > largestAllowed;
        for (float& sample : guitar) {
            sample += 1.0F;
        }
    }

    void afterRig(AudioBlock output) noexcept override {
        for (int channel = 0; channel < output.numChannels(); ++channel) {
            for (float& sample : output.channel(channel)) {
                sample += 10.0F;
            }
        }
    }

    int largestAllowed = 0;
    bool isTooLong = false;
};

} // namespace

TEST_CASE("Audio tools work before and after the rig", "[app][audio]") {
    DoublingRig rig;
    AddingTool tool;
    AudioToolChain chain{rig, {&tool}};
    FakeAudioDevice device; // Announces 64 samples.
    chain.audioDeviceAboutToStart(&device);
    const std::vector<float> guitar(150, 3.0F);
    std::vector<float> left(150);
    std::vector<float> right(150);
    const std::array<const float*, 1> inputs{guitar.data()};
    const std::array<float*, 2> outputs{left.data(), right.data()};

    chain.audioDeviceIOCallbackWithContext(inputs.data(), 1, outputs.data(), 2, 150, {});

    CHECK(left == std::vector<float>(150, 18.0F));
    CHECK(right == left);
    CHECK_FALSE(tool.isTooLong);
}

TEST_CASE("Audio tools hear silence without an input", "[app][audio]") {
    DoublingRig rig;
    AddingTool tool;
    AudioToolChain chain{rig, {&tool}};
    FakeAudioDevice device;
    chain.audioDeviceAboutToStart(&device);
    std::vector<float> left(64);
    const std::array<float*, 1> outputs{left.data()};

    chain.audioDeviceIOCallbackWithContext(nullptr, 0, outputs.data(), 1, 64, {});

    CHECK(left == std::vector<float>(64, 12.0F));
}
