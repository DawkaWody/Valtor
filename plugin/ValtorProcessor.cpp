#include "plugin/ValtorProcessor.h"

#include "engine/units/utility/LevelUnit.h"
#include "model/rig/DefaultRig.h"
#include "model/rig/ParameterIds.h"
#include "plugin/ValtorEditor.h"

namespace valtor::plugin {

namespace {

namespace ids = model::parameter_ids;

constexpr int parameterVersion = 1;

std::unique_ptr<juce::AudioParameterFloat>
makeLevelParameter(const char* id, const juce::String& name) {
    constexpr float stepDb = 0.1F;
    const auto& level = engine::LevelUnit::staticDescription().parameters[engine::LevelUnit::level];
    return std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{id, parameterVersion},
        name,
        juce::NormalisableRange<float>{level.minimum, level.maximum, stepDb},
        level.defaultValue,
        juce::AudioParameterFloatAttributes().withLabel("dB")
    );
}

juce::AudioProcessorValueTreeState::ParameterLayout makeParameterLayout() {
    return {
        makeLevelParameter(ids::inputLevel, "Input level"),
        makeLevelParameter(ids::outputLevel, "Output level"),
    };
}

void setParameterValue(
    const juce::AudioProcessorValueTreeState& parameters, const char* id, float value
) {
    auto* parameter = parameters.getParameter(id);
    jassert(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

} // namespace

ValtorProcessor::ValtorProcessor()
    : AudioProcessor(
          BusesProperties()
              .withInput("Input", juce::AudioChannelSet::mono())
              .withOutput("Output", juce::AudioChannelSet::stereo())
      )
    , parameters(*this, nullptr, "parameters", makeParameterLayout())
    , inputLevelDb(*parameters.getRawParameterValue(ids::inputLevel))
    , outputLevelDb(*parameters.getRawParameterValue(ids::outputLevel)) {
    rig.restore(model::defaultRig().units);
    history.reset(rig.snapshot());
}

void ValtorProcessor::notifyRigEdited() {
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

void ValtorProcessor::prepareToPlay(double sampleRate, int maximumBlockSize) {
    signalPath.prepare(sampleRate, maximumBlockSize, getTotalNumOutputChannels());
    rig.prepare({
        .sampleRate = sampleRate,
        .maximumBlockSize = maximumBlockSize,
        .numChannels = getTotalNumOutputChannels(),
    });
    applyParameters();
    signalPath.reset();
    setLatencySamples(signalPath.latencySamples());
}

void ValtorProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& /*midi*/) {
    const juce::ScopedNoDenormals noDenormals;
    applyParameters();
    const engine::AudioBlock block{
        buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples()
    };
    signalPath.process(block, getTotalNumInputChannels());
}

void ValtorProcessor::applyParameters() noexcept {
    signalPath.setInputLevel(inputLevelDb.load(std::memory_order_relaxed));
    signalPath.setOutputLevel(outputLevelDb.load(std::memory_order_relaxed));
}

bool ValtorProcessor::isBusesLayoutSupported(const BusesLayout& layout) const {
    const auto input = layout.getMainInputChannelSet();
    const auto output = layout.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono();
    const auto stereo = juce::AudioChannelSet::stereo();
    return (input == mono && (output == mono || output == stereo)) ||
           (input == stereo && output == stereo);
}

void ValtorProcessor::getStateInformation(juce::MemoryBlock& destination) {
    const auto json = model::toJson(currentState());
    destination.replaceAll(json.data(), json.size());
}

void ValtorProcessor::setStateInformation(const void* data, int sizeInBytes) {
    const std::string_view json{
        static_cast<const char*>(data), static_cast<std::size_t>(juce::jmax(0, sizeInBytes))
    };
    // Damaged data keeps the current sound rather than resetting it.
    if (const auto state = model::rigStateFromJson(json)) {
        restore(*state);
    }
}

model::RigState ValtorProcessor::currentState() const {
    return {
        .inputLevelDb = inputLevelDb.load(),
        .outputLevelDb = outputLevelDb.load(),
        .units = rig.state(),
    };
}

void ValtorProcessor::restore(const model::RigState& state) {
    setParameterValue(parameters, ids::inputLevel, state.inputLevelDb);
    setParameterValue(parameters, ids::outputLevel, state.outputLevelDb);
    rig.restore(state.units);
    history.reset(rig.snapshot());
}

juce::AudioProcessorEditor* ValtorProcessor::createEditor() {
    return new ValtorEditor(*this);
}

} // namespace valtor::plugin
