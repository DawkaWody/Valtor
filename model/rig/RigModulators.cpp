// The part of RigController that edits modulators.

#include "engine/core/ParameterPosition.h"
#include "model/rig/RigController.h"

#include <algorithm>

namespace valtor::model {

namespace {

bool isPlace(int modulator) {
    return modulator >= 0 && modulator < engine::numModulators;
}

/// The knob as it is moved now by modulators with these values.
KnobModulation
movedKnob(const engine::UnitSlot& slot, std::size_t index, const engine::ModulatorValues& values) {
    const int knob = static_cast<int>(index);
    KnobModulation result;
    float movement = 0.0F;
    for (std::size_t i = 0; i < values.size(); ++i) {
        result.amounts[i] = slot.modulation(knob, static_cast<int>(i));
        movement += result.amounts[i].value_or(0.0F) * values[i];
    }
    const float set =
        engine::positionOfValue(slot.description().parameters[index], slot.parameter(knob));
    result.position = std::clamp(set + movement, 0.0F, 1.0F);
    return result;
}

} // namespace

bool KnobModulation::isModulated() const {
    return std::ranges::any_of(amounts, [](const auto& amount) { return amount.has_value(); });
}

std::vector<KnobModulation>
RigController::modulationOf(const engine::UnitSlot& slot, const engine::ModulatorValues& values) {
    std::vector<KnobModulation> knobs;
    knobs.reserve(slot.description().parameters.size());
    for (std::size_t i = 0; i < slot.description().parameters.size(); ++i) {
        knobs.push_back(movedKnob(slot, i, values));
    }
    return knobs;
}

std::optional<int> RigController::addModulator(engine::ModulatorKind kind) {
    const std::scoped_lock lock{mutex};
    for (int number = 0; number < engine::numModulators; ++number) {
        if (!modulatorBank->kindAt(number)) {
            modulatorBank->add(number, kind);
            return number;
        }
    }
    return std::nullopt;
}

void RigController::removeModulator(int modulator) {
    const std::scoped_lock lock{mutex};
    if (!isPlace(modulator)) {
        return;
    }
    forEachUnit(entries, [modulator](const Entry& entry) {
        for (int i = 0; i < entry.slot->switchIndex(); ++i) {
            entry.slot->setModulation(i, modulator, std::nullopt);
        }
    });
    modulatorBank->remove(modulator);
}

void RigController::setModulatorParameter(int modulator, int index, float value) {
    const std::scoped_lock lock{mutex};
    const auto kind = isPlace(modulator) ? modulatorBank->kindAt(modulator) : std::nullopt;
    if (kind && index >= 0 &&
        static_cast<std::size_t>(index) < engine::descriptionOf(*kind).parameters.size()) {
        modulatorBank->setParameter(modulator, index, value);
    }
}

std::vector<ModulatorInfo> RigController::modulators() const {
    const std::scoped_lock lock{mutex};
    const auto values = modulatorBank->shownValues();
    std::vector<ModulatorInfo> result;
    for (int number = 0; number < engine::numModulators; ++number) {
        const auto kind = modulatorBank->kindAt(number);
        if (!kind) {
            continue;
        }
        ModulatorInfo info{
            .number = number,
            .kind = *kind,
            .parameters = {},
            .value = values[static_cast<std::size_t>(number)],
        };
        const auto numParameters = static_cast<int>(engine::descriptionOf(*kind).parameters.size());
        for (int i = 0; i < numParameters; ++i) {
            info.parameters.push_back(modulatorBank->parameter(number, i));
        }
        result.push_back(std::move(info));
    }
    return result;
}

bool RigController::setModulation(InstanceId id, int index, int modulator, float amount) {
    const std::scoped_lock lock{mutex};
    const auto* entry = find(id);
    if (entry == nullptr || index < 0 || index >= entry->slot->switchIndex() ||
        !engine::canBeModulated(
            entry->slot->description().parameters[static_cast<std::size_t>(index)]
        ) ||
        !isPlace(modulator) || !modulatorBank->kindAt(modulator)) {
        return false;
    }
    int numOthers = 0;
    forEachUnit(entries, [&](const Entry& other) {
        for (int i = 0; i < other.slot->switchIndex(); ++i) {
            const bool isSame = other.instanceId == id && i == index;
            numOthers += !isSame && other.slot->modulation(i, modulator) ? 1 : 0;
        }
    });
    if (numOthers >= maximumModulatorTargets) {
        return false;
    }
    entry->slot->setModulation(index, modulator, amount);
    return true;
}

void RigController::clearModulation(InstanceId id, int index, int modulator) {
    const std::scoped_lock lock{mutex};
    const auto* entry = find(id);
    if (entry != nullptr && index >= 0 && index < entry->slot->switchIndex() &&
        isPlace(modulator)) {
        entry->slot->setModulation(index, modulator, std::nullopt);
    }
}

} // namespace valtor::model
