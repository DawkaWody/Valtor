#include "engine/core/UnitSlot.h"

#include "engine/core/ParameterPosition.h"

#include <algorithm>
#include <cassert>

namespace valtor::engine {

UnitSlot::UnitSlot(std::unique_ptr<Unit> unitToOwn)
    : unit(std::move(unitToOwn))
    , parameters(unit->description().parameters.size())
    , automationSlots(parameters.size() + 1) {
    for (auto& slot : automationSlots) {
        slot.store(noAutomationSlot);
    }
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        parameters[i].store(unit->description().parameters[i].defaultValue);
    }
}

const UnitDescription& UnitSlot::description() const noexcept {
    return unit->description();
}

void UnitSlot::setParameter(int index, float value) noexcept {
    assert(index >= 0 && index < static_cast<int>(parameters.size()));
    const auto position = static_cast<std::size_t>(index);
    const auto& range = description().parameters[position];
    parameters[position].store(
        std::clamp(value, range.minimum, range.maximum), std::memory_order_relaxed
    );
}

float UnitSlot::parameter(int index) const noexcept {
    assert(index >= 0 && index < static_cast<int>(parameters.size()));
    return parameters[static_cast<std::size_t>(index)].load(std::memory_order_relaxed);
}

void UnitSlot::setBypassed(bool shouldBeBypassed) noexcept {
    bypassed.store(shouldBeBypassed, std::memory_order_relaxed);
}

bool UnitSlot::isBypassed() const noexcept {
    return bypassed.load(std::memory_order_relaxed);
}

void UnitSlot::setAutomationSlot(int index, int automationSlot) noexcept {
    assert(index >= 0 && index <= switchIndex());
    automationSlots[static_cast<std::size_t>(index)].store(
        automationSlot, std::memory_order_relaxed
    );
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
    // Nothing is known about the unit's settings now, so all are sent again.
    appliedParameters.clear();
    appliedParameters.reserve(parameters.size());
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        appliedParameters.push_back(parameters[i].load(std::memory_order_relaxed));
        unit->setParameter(static_cast<int>(i), appliedParameters.back());
    }
    unit->reset();

    dryAudio.prepare(spec.numChannels, spec.maximumBlockSize);
    dryDelay.prepare(spec.numChannels, unit->latencySamples());
    effectAmount.setTarget(isBypassed() ? 0.0F : 1.0F);
    effectAmount.prepare(spec.sampleRate);
}

void UnitSlot::process(AudioBlock block) noexcept {
    const bool wasSilent = effectAmount.value() == 0.0F && !effectAmount.isRamping();
    effectAmount.setTarget(isBypassed() ? 0.0F : 1.0F);

    const bool isFading = effectAmount.isRamping();
    const bool isLate = unit->latencySamples() > 0;
    if (isFading || isLate) {
        storeDryAudio(block); // Always when late, so that a bypass finds the past sound.
    }
    if (isFading) {
        if (wasSilent) {
            applyChangedParameters();
            unit->reset(); // Drops sound left over from before the bypass.
        }
        processWithFade(block);
    } else if (!wasSilent) {
        applyChangedParameters();
        unit->process(block);
    } else if (isLate) {
        const auto dry = dryAudio.block(block.numChannels(), block.numSamples());
        for (int channel = 0; channel < block.numChannels(); ++channel) {
            std::ranges::copy(dry.channel(channel), block.channel(channel).begin());
        }
    }

    for (int channel = 0; channel < block.numChannels(); ++channel) {
        peakMeter.push(block.channel(channel));
    }
}

void UnitSlot::storeDryAudio(AudioBlock block) noexcept {
    const auto dry = dryAudio.block(block.numChannels(), block.numSamples());
    for (int channel = 0; channel < block.numChannels(); ++channel) {
        std::ranges::copy(block.channel(channel), dry.channel(channel).begin());
    }
    dryDelay.process(dry);
}

void UnitSlot::applyChangedParameters() noexcept {
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        const float value = parameters[i].load(std::memory_order_relaxed);
        if (value != appliedParameters[i]) {
            appliedParameters[i] = value;
            unit->setParameter(static_cast<int>(i), value);
        }
    }
}

void UnitSlot::processWithFade(AudioBlock block) noexcept {
    applyChangedParameters();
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
