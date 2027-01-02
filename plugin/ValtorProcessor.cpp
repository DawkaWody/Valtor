#include "plugin/ValtorProcessor.h"

#include "engine/units/utility/LevelUnit.h"
#include "model/rig/DefaultRig.h"
#include "model/rig/ParameterIds.h"
#include "plugin/ValtorEditor.h"

#include <utility>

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
    juce::AudioProcessorValueTreeState::ParameterLayout layout{
        makeLevelParameter(ids::inputLevel, "Input level"),
        makeLevelParameter(ids::outputLevel, "Output level"),
    };
    for (int slot = 0; slot < engine::numAutomationSlots; ++slot) {
        layout.add(std::make_unique<AutomationParameter>(slot));
    }
    // Last, so that the parameters of earlier versions keep their positions.
    layout.add(
        std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{ids::scene, parameterVersion}, "Scene", 1, engine::numScenes, 1
        )
    );
    return layout;
}

void store(const model::RigState& state, juce::MemoryBlock& destination) {
    const auto json = model::toJson(state);
    destination.replaceAll(json.data(), json.size());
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
    , outputLevelDb(*parameters.getRawParameterValue(ids::outputLevel))
    , sceneNumber(*parameters.getRawParameterValue(ids::scene))
    , automation(automationSlots(), rig) {
    rig.restore(model::defaultRig().units);
    history.reset(rig.snapshot());
}

HostAutomation::Slots ValtorProcessor::automationSlots() const {
    HostAutomation::Slots slots{};
    for (int i = 0; i < engine::numAutomationSlots; ++i) {
        auto* parameter = parameters.getParameter(AutomationParameter::idFor(i));
        slots.at(static_cast<std::size_t>(i)) = dynamic_cast<AutomationParameter*>(parameter);
        jassert(slots.at(static_cast<std::size_t>(i)) != nullptr);
    }
    return slots;
}

ui::AutomationHost* ValtorProcessor::automationHost() {
    return wrapperType == wrapperType_Undefined ? nullptr : &automation;
}

int ValtorProcessor::requestedScene() const noexcept {
    return juce::roundToInt(sceneNumber.load(std::memory_order_relaxed)) - 1;
}

juce::RangedAudioParameter& ValtorProcessor::sceneParameter() const {
    auto* parameter = parameters.getParameter(ids::scene);
    jassert(parameter != nullptr);
    return *parameter;
}

void ValtorProcessor::notifySceneSelected() {
    // Between begin and end, a DAW records the change instead of undoing it.
    auto& parameter = sceneParameter();
    parameter.beginChangeGesture();
    setParameterValue(parameters, ids::scene, static_cast<float>(rig.scenes().selected + 1));
    parameter.endChangeGesture();
}

void ValtorProcessor::notifyRigEdited() {
    // Undo and presets may switch the scene. If the DAW asks for an empty scene,
    // another one plays, which must not overwrite what the DAW asks for.
    const auto scenes = rig.scenes();
    if (scenes.selected != requestedScene() && scenes.isUsed(requestedScene())) {
        setParameterValue(parameters, ids::scene, static_cast<float>(scenes.selected + 1));
    }
    setLatencySamples(signalPath.latencySamples());
    const bool haveNamesChanged = automation.followRig();
    updateHostDisplay(
        ChangeDetails{}.withNonParameterStateChanged(true).withParameterInfoChanged(
            haveNamesChanged
        )
    );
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
    signalPath.rig().setScene(requestedScene());
    automation.applyTo(signalPath.rig());
    // Some hosts say that they are exporting only now, on the audio thread. That is
    // safe, because no quality has another delay or needs anything to be built.
    signalPath.rig().setQuality(quality->current(isNonRealtime()));
    signalPath.rig().setSongTime(songTime());
    const engine::AudioBlock block{
        buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples()
    };
    signalPath.process(block, getTotalNumInputChannels());
}

engine::SongTime ValtorProcessor::songTime() const {
    engine::SongTime time;
    const auto* host = getPlayHead();
    const auto position = host != nullptr ? host->getPosition() : juce::nullopt;
    if (!position) {
        return time;
    }
    time.beatsPerMinute = position->getBpm().orFallback(time.beatsPerMinute);
    if (const auto beat = position->getPpqPosition(); beat && position->getIsPlaying()) {
        time.beat = *beat;
    }
    return time;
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
    store(stateWith(model::RigController::unitsOf(audition.original())), destination);
}

void ValtorProcessor::getHeardState(juce::MemoryBlock& destination) const {
    store(stateWith(rig.state()), destination);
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

model::RigState ValtorProcessor::stateWith(model::RigUnits units) const {
    return {
        .inputLevelDb = inputLevelDb.load(),
        .outputLevelDb = outputLevelDb.load(),
        .units = std::move(units),
    };
}

void ValtorProcessor::restore(const model::RigState& state) {
    setParameterValue(parameters, ids::inputLevel, state.inputLevelDb);
    setParameterValue(parameters, ids::outputLevel, state.outputLevelDb);
    audition.stop();
    rig.restore(state.units);
    setParameterValue(parameters, ids::scene, static_cast<float>(rig.scenes().selected + 1));
    history.reset(rig.snapshot());
    setLatencySamples(signalPath.latencySamples());
    if (automation.followRig()) {
        updateHostDisplay(ChangeDetails{}.withParameterInfoChanged(true));
    }
}

juce::AudioProcessorEditor* ValtorProcessor::createEditor() {
    return new ValtorEditor(*this);
}

} // namespace valtor::plugin
