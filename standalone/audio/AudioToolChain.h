#pragma once

#include "standalone/audio/AudioTool.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <vector>

namespace valtor::standalone {

/// Runs the tools around the player of the rig, in the order given. A tool after
/// the recorder is heard but not recorded.
class AudioToolChain final : public juce::AudioIODeviceCallback {
public:
    /// All must outlive this object.
    AudioToolChain(juce::AudioIODeviceCallback& rigPlayer, std::vector<AudioTool*> audioTools);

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
    juce::AudioIODeviceCallback& player;
    std::vector<AudioTool*> tools;
    std::vector<float> guitar;
};

} // namespace valtor::standalone
