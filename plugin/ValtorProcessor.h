#pragma once

#include "engine/core/SignalPath.h"
#include "engine/modulators/SongTime.h"
#include "model/history/RigHistory.h"
#include "model/rig/RigController.h"
#include "model/rig/RigState.h"
#include "model/settings/QualitySetting.h"
#include "model/variations/VariationAudition.h"
#include "plugin/HostAutomation.h"
#include "plugin/UserDataFolder.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

namespace valtor::plugin {

/// The quality chosen on this computer.
class SharedQuality final : public model::QualitySetting {
public:
    SharedQuality()
        : QualitySetting(userSettingsFolder() / "quality.json") {}
};

/// Connects the sound engine to a DAW or to the standalone app.
class ValtorProcessor final : public juce::AudioProcessor {
public:
    ValtorProcessor();

    [[nodiscard]] juce::AudioProcessorValueTreeState& parameterState() { return parameters; }

    [[nodiscard]] model::RigController& rigController() { return rig; }

    [[nodiscard]] model::RigHistory& rigHistory() { return history; }

    [[nodiscard]] model::VariationAudition& variationAudition() { return audition; }

    [[nodiscard]] model::QualitySetting& qualitySetting() { return *quality; }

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

    /// Stores the rig as the user has made it, without a variation that they are only
    /// listening to.
    void getStateInformation(juce::MemoryBlock& destination) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    /// The same with the variation, for recordings that have to match their rig.
    void getHeardState(juce::MemoryBlock& destination) const;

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
    /// The tempo and position of the DAW, as far as it tells them.
    [[nodiscard]] engine::SongTime songTime() const;
    [[nodiscard]] model::RigState stateWith(model::RigUnits units) const;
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
    model::VariationAudition audition{rig};
    HostAutomation automation;
    /// One for all copies in a DAW, so that a choice reaches them all at once.
    juce::SharedResourcePointer<SharedQuality> quality;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ValtorProcessor)
};

} // namespace valtor::plugin
