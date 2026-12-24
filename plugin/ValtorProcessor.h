#pragma once

#include "engine/core/SignalPath.h"
#include "model/history/RigHistory.h"
#include "model/rig/RigController.h"
#include "model/rig/RigState.h"
#include "plugin/HostAutomation.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace valtor::plugin {

/// Connects the sound engine to a DAW or to the standalone app.
class ValtorProcessor final : public juce::AudioProcessor {
public:
    ValtorProcessor();

    [[nodiscard]] juce::AudioProcessorValueTreeState& parameterState() { return parameters; }

    [[nodiscard]] model::RigController& rigController() { return rig; }

    [[nodiscard]] model::RigHistory& rigHistory() { return history; }

    /// Nothing outside a DAW, where automation would have no use.
    [[nodiscard]] ui::AutomationHost* automationHost();

    /// Tells the DAW about a change to the rig.
    void notifyRigEdited();

    /// Tells the DAW that the user has selected a scene.
    void notifySceneSelected();

    [[nodiscard]] engine::PeakMeter& inputMeter() { return signalPath.inputMeter(); }

    [[nodiscard]] engine::PeakMeter& outputMeter() { return signalPath.outputMeter(); }

    [[nodiscard]] const engine::SampleTap& inputTap() const { return signalPath.inputTap(); }

    void prepareToPlay(double sampleRate, int maximumBlockSize) override;

    void releaseResources() override {}

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using juce::AudioProcessor::processBlock;

    [[nodiscard]] bool isBusesLayoutSupported(const BusesLayout& layout) const override;

    void getStateInformation(juce::MemoryBlock& destination) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    [[nodiscard]] juce::AudioProcessorEditor* createEditor() override;

    [[nodiscard]] bool hasEditor() const override { return true; }

    [[nodiscard]] const juce::String getName() const override { return "Valtor"; }

    [[nodiscard]] bool acceptsMidi() const override { return false; }

    [[nodiscard]] bool producesMidi() const override { return false; }

    [[nodiscard]] double getTailLengthSeconds() const override { return 0.0; }

    // Valtor has its own preset library, so it offers the host a single program.
    [[nodiscard]] int getNumPrograms() override { return 1; }

    [[nodiscard]] int getCurrentProgram() override { return 0; }

    void setCurrentProgram(int /*index*/) override {}

    [[nodiscard]] const juce::String getProgramName(int /*index*/) override { return {}; }

    void changeProgramName(int /*index*/, const juce::String& /*newName*/) override {}

private:
    void applyParameters() noexcept;
    [[nodiscard]] model::RigState currentState() const;
    void restore(const model::RigState& state);
    [[nodiscard]] HostAutomation::Slots automationSlots() const;
    /// The scene that the DAW has asked for, from 0. It may be empty.
    [[nodiscard]] int requestedScene() const noexcept;
    [[nodiscard]] juce::RangedAudioParameter& sceneParameter() const;

    juce::AudioProcessorValueTreeState parameters;
    const std::atomic<float>& inputLevelDb;
    const std::atomic<float>& outputLevelDb;
    const std::atomic<float>& sceneNumber;
    engine::SignalPath signalPath;
    model::RigController rig{signalPath.rig()};
    model::RigHistory history;
    HostAutomation automation;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ValtorProcessor)
};

} // namespace valtor::plugin
