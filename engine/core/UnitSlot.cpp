#include "engine/core/UnitSlot.h"

#include "engine/core/ParameterPosition.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>

namespace valtor::engine {

namespace {

/// Echoes below -90 dB are over.
constexpr float quietPeak = 3e-5F;

constexpr float noModulation = std::numeric_limits<float>::quiet_NaN();

} // namespace

UnitSlot::UnitSlot(
    std::unique_ptr<Unit> unitToOwn, std::shared_ptr<const SceneSelection> sceneSelection
)
    : unit(std::move(unitToOwn))
    , selection(std::move(sceneSelection))
    , numParameters(unit->description().parameters.size())
    , parameters(numParameters * numScenes)
    , automationSlots(numParameters + 1)
    , modulationAmounts(numParameters * numModulators)
    , movements(numParameters) {
    for (auto& amount : modulationAmounts) {
        amount.store(noModulation);
    }
    for (auto& slot : automationSlots) {
        slot.store(noAutomationSlot);
    }
    for (int i = 0; i < switchIndex(); ++i) {
        setParameterInAllScenes(
            i, unit->description().parameters[static_cast<std::size_t>(i)].defaultValue
        );
    }
}

const UnitDescription& UnitSlot::description() const noexcept {
    return unit->description();
}

std::atomic<float>& UnitSlot::storedParameter(int scene, int index) noexcept {
    // The value is part of this object, which can be changed here.
    return const_cast<std::atomic<float>&>(std::as_const(*this).storedParameter(scene, index));
}

const std::atomic<float>& UnitSlot::storedParameter(int scene, int index) const noexcept {
    assert(scene >= 0 && scene < numScenes);
    assert(index >= 0 && index < switchIndex());
    return parameters
        [static_cast<std::size_t>(scene) * numParameters + static_cast<std::size_t>(index)];
}

void UnitSlot::setParameterIn(int scene, int index, float value) noexcept {
    auto& stored = storedParameter(scene, index);
    const auto& range = description().parameters[static_cast<std::size_t>(index)];
    stored.store(std::clamp(value, range.minimum, range.maximum), std::memory_order_relaxed);
}

float UnitSlot::parameterIn(int scene, int index) const noexcept {
    return storedParameter(scene, index).load(std::memory_order_relaxed);
}

void UnitSlot::setParameterInAllScenes(int index, float value) noexcept {
    for (int scene = 0; scene < numScenes; ++scene) {
        setParameterIn(scene, index, value);
    }
}

void UnitSlot::setParameter(int index, float value) noexcept {
    if (automationSlot(index) != noAutomationSlot) {
        setParameterInAllScenes(index, value);
    } else {
        setParameterIn(selection->selected(), index, value);
    }
}

float UnitSlot::parameter(int index) const noexcept {
    return parameterIn(selection->selected(), index);
}

void UnitSlot::setBypassedIn(int scene, bool shouldBeBypassed) noexcept {
    assert(scene >= 0 && scene < numScenes);
    bypassed[static_cast<std::size_t>(scene)].store(shouldBeBypassed, std::memory_order_relaxed);
}

bool UnitSlot::isBypassedIn(int scene) const noexcept {
    assert(scene >= 0 && scene < numScenes);
    return bypassed[static_cast<std::size_t>(scene)].load(std::memory_order_relaxed);
}

void UnitSlot::setBypassedInAllScenes(bool shouldBeBypassed) noexcept {
    for (int scene = 0; scene < numScenes; ++scene) {
        setBypassedIn(scene, shouldBeBypassed);
    }
}

void UnitSlot::setBypassed(bool shouldBeBypassed) noexcept {
    if (automationSlot(switchIndex()) != noAutomationSlot) {
        setBypassedInAllScenes(shouldBeBypassed);
    } else {
        setBypassedIn(selection->selected(), shouldBeBypassed);
    }
}

bool UnitSlot::isBypassed() const noexcept {
    return isBypassedIn(selection->selected());
}

void UnitSlot::copyScene(int source, int destination) noexcept {
    setBypassedIn(destination, isBypassedIn(source));
    for (int i = 0; i < switchIndex(); ++i) {
        setParameterIn(destination, i, parameterIn(source, i));
    }
}

void UnitSlot::setAutomationSlot(int index, int automationSlot) noexcept {
    assert(index >= 0 && index <= switchIndex());
    automationSlots[static_cast<std::size_t>(index)].store(
        automationSlot, std::memory_order_relaxed
    );
    if (automationSlot == noAutomationSlot) {
        return;
    }
    if (index == switchIndex()) {
        setBypassedInAllScenes(isBypassed());
    } else {
        setParameterInAllScenes(index, parameter(index));
    }
}

int UnitSlot::automationSlot(int index) const noexcept {
    assert(index >= 0 && index <= switchIndex());
    return automationSlots[static_cast<std::size_t>(index)].load(std::memory_order_relaxed);
}

void UnitSlot::applyAutomation(int automationSlot, float position) noexcept {
    for (int index = 0; index <= switchIndex(); ++index) {
        if (this->automationSlot(index) != automationSlot) {
            continue;
        }
        if (index == switchIndex()) {
            setBypassed(position < 0.5F);
        } else {
            const auto& range = description().parameters[static_cast<std::size_t>(index)];
            setParameter(index, valueAtPosition(range, position));
        }
    }
}

std::size_t UnitSlot::modulationPosition(int index, int modulator) const noexcept {
    assert(index >= 0 && index < switchIndex());
    assert(modulator >= 0 && modulator < numModulators);
    return static_cast<std::size_t>(index) * numModulators + static_cast<std::size_t>(modulator);
}

void UnitSlot::setModulation(int index, int modulator, std::optional<float> amount) noexcept {
    assert(!amount || canBeModulated(description().parameters[static_cast<std::size_t>(index)]));
    modulationAmounts[modulationPosition(index, modulator)].store(
        amount ? std::clamp(*amount, -1.0F, 1.0F) : noModulation, std::memory_order_relaxed
    );
    hasModulation.store(
        std::ranges::any_of(
            modulationAmounts,
            [](const auto& stored) { return !std::isnan(stored.load(std::memory_order_relaxed)); }
        ),
        std::memory_order_relaxed
    );
}

std::optional<float> UnitSlot::modulation(int index, int modulator) const noexcept {
    const float amount =
        modulationAmounts[modulationPosition(index, modulator)].load(std::memory_order_relaxed);
    return std::isnan(amount) ? std::nullopt : std::optional{amount};
}

void UnitSlot::applyModulators(const ModulatorValues& values) noexcept {
    const bool wasModulated =
        std::exchange(isModulated, hasModulation.load(std::memory_order_relaxed));
    if (!isModulated && !wasModulated) {
        return;
    }
    for (std::size_t i = 0; i < numParameters; ++i) {
        float movement = 0.0F;
        for (int modulator = 0; modulator < numModulators; ++modulator) {
            const auto amount = modulation(static_cast<int>(i), modulator);
            movement += amount.value_or(0.0F) * values[static_cast<std::size_t>(modulator)];
        }
        movements[i] = movement;
    }
}

int UnitSlot::latencySamples() const noexcept {
    return unit->latencySamples();
}

bool UnitSlot::loadFile(const std::filesystem::path& file) {
    return unit->loadFile(file);
}

FileProblem UnitSlot::fileProblem() const noexcept {
    return unit->fileProblem();
}

CapturedGear UnitSlot::capturedGear() const noexcept {
    return unit->capturedGear();
}

void UnitSlot::prepare(const ProcessSpec& spec) {
    unit->prepare(spec);
    dryAudio.prepare(spec.numChannels, spec.maximumBlockSize);
    numChannels = spec.numChannels;
    effectAmount.prepare(spec.sampleRate);
    longestEchoGap = static_cast<int>(description().longestEchoGapSeconds * spec.sampleRate);
    restart();
}

void UnitSlot::restart() {
    // Modulators move the knobs again from where they are set.
    std::ranges::fill(movements, 0.0F);
    isModulated = false;

    // Nothing is known about the unit's settings now, so all are sent again.
    appliedParameters.clear();
    appliedParameters.reserve(numParameters);
    for (int i = 0; i < switchIndex(); ++i) {
        appliedParameters.push_back(parameter(i));
        unit->setParameter(i, appliedParameters.back());
    }
    unit->reset();

    dryDelay.prepare(numChannels, unit->latencySamples());
    effectAmount.setTarget(isBypassed() ? 0.0F : 1.0F);
    effectAmount.reset();
    hasEchoesLeft = false;
    quietSamples = 0;
}

void UnitSlot::process(AudioBlock block) noexcept {
    // Read once, because another thread may switch at any time.
    const int scene = selection->selected();
    if (longestEchoGap > 0) {
        processRingingOut(block, scene);
    } else {
        processCuttingOff(block, scene);
    }

    for (int channel = 0; channel < block.numChannels(); ++channel) {
        peakMeter.push(block.channel(channel));
    }
}

void UnitSlot::processCuttingOff(AudioBlock block, int scene) noexcept {
    const bool wasSilent = effectAmount.value() == 0.0F && !effectAmount.isRamping();
    effectAmount.setTarget(isBypassedIn(scene) ? 0.0F : 1.0F);

    const bool isFading = effectAmount.isRamping();
    const bool isLate = unit->latencySamples() > 0;
    if (isFading || isLate) {
        storeDryAudio(block); // Always when late, so that a bypass finds the past sound.
    }
    if (isFading) {
        if (wasSilent) {
            applyChangedParameters(scene);
            unit->reset(); // Drops sound left over from before the bypass.
        }
        processWithFade(block, scene);
    } else if (!wasSilent) {
        applyChangedParameters(scene);
        unit->process(block);
    } else if (isLate) {
        const auto dry = dryAudio.block(block.numChannels(), block.numSamples());
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            std::ranges::copy(dry.channel(channel), block.channel(channel).begin());
        }
    }
}

/// Switches off by fading out what goes into the unit, not what comes out.
void UnitSlot::processRingingOut(AudioBlock block, int scene) noexcept {
    const bool isOn = !isBypassedIn(scene);
    effectAmount.setTarget(isOn ? 1.0F : 0.0F);
    if (isOn) { // While off, echoes keep the settings that they were played with.
        applyChangedParameters(scene);
        if (!hasEchoesLeft) {
            unit->reset();
        }
        hasEchoesLeft = true;
        quietSamples = 0;
    }

    const bool isFullyOn = isOn && !effectAmount.isRamping();
    const bool isLate = unit->latencySamples() > 0;
    if (isFullyOn && !isLate) {
        unit->process(block);
        return;
    }
    if (!hasEchoesLeft && !isLate) {
        return;
    }

    divideInput(block);
    if (hasEchoesLeft) {
        unit->process(block);
    }
    if (!isOn && !effectAmount.isRamping()) {
        stopWhenQuiet(block);
    }
    const auto dry = dryAudio.block(block.numChannels(), block.numSamples());
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        const auto output = block.channel(channel);
        std::ranges::transform(output, dry.channel(channel), output.begin(), std::plus<>{});
    }
}

/// Leaves the share of the sound for the unit in the block and puts the rest in
/// the dry audio.
void UnitSlot::divideInput(AudioBlock block) noexcept {
    const auto dry = dryAudio.block(block.numChannels(), block.numSamples());
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const float amount = effectAmount.next();
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            float& input = block.channel(channel)[sample];
            dry.channel(channel)[sample] = (1.0F - amount) * input;
            input *= amount;
        }
    }
    dryDelay.process(dry);
}

void UnitSlot::stopWhenQuiet(AudioBlock echoes) noexcept {
    for (int channel = 0; channel < echoes.numChannels(); ++channel) {
        const bool isQuiet = std::ranges::all_of(echoes.channel(channel), [](float sample) {
            return std::abs(sample) < quietPeak;
        });
        if (!isQuiet) {
            quietSamples = 0;
            return;
        }
    }
    quietSamples += echoes.numSamples();
    hasEchoesLeft = quietSamples < longestEchoGap;
}

void UnitSlot::storeDryAudio(AudioBlock block) noexcept {
    const auto dry = dryAudio.block(block.numChannels(), block.numSamples());
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        std::ranges::copy(block.channel(channel), dry.channel(channel).begin());
    }
    dryDelay.process(dry);
}

void UnitSlot::applyChangedParameters(int scene) noexcept {
    for (std::size_t i = 0; i < numParameters; ++i) {
        const float value = movedValue(
            description().parameters[i], parameterIn(scene, static_cast<int>(i)), movements[i]
        );
        if (value != appliedParameters[i]) {
            appliedParameters[i] = value;
            unit->setParameter(static_cast<int>(i), value);
        }
    }
}

void UnitSlot::processWithFade(AudioBlock block, int scene) noexcept {
    if (!isBypassedIn(scene)) { // A sound that fades out keeps its settings.
        applyChangedParameters(scene);
    }
    unit->process(block);

    const auto dryBlock = dryAudio.block(block.numChannels(), block.numSamples());
    for (std::size_t sample = 0; sample < static_cast<std::size_t>(block.numSamples()); ++sample) {
        const float amount = effectAmount.next();
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            const float dry = dryBlock.channel(channel)[sample];
            float& output = block.channel(channel)[sample];
            output = dry + amount * (output - dry);
        }
    }
}

} // namespace valtor::engine
