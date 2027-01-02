#include "model/rig/ModulatorSettings.h"

#include <cstddef>

namespace valtor::model {

ModulatorList modulatorsOf(const engine::ModulatorBank& bank) {
    ModulatorList modulators;
    for (int number = 0; number < engine::numModulators; ++number) {
        const auto kind = bank.kindAt(number);
        if (!kind) {
            continue;
        }
        const auto& description = engine::descriptionOf(*kind);
        ModulatorState state{.kindId = std::string{description.id}, .parameters = {}};
        for (std::size_t i = 0; i < description.parameters.size(); ++i) {
            state.parameters.emplace(
                description.parameters[i].id, bank.parameter(number, static_cast<int>(i))
            );
        }
        modulators[static_cast<std::size_t>(number)] = std::move(state);
    }
    return modulators;
}

void applyModulators(engine::ModulatorBank& bank, const ModulatorList& modulators) {
    for (int number = 0; number < engine::numModulators; ++number) {
        const auto& state = modulators[static_cast<std::size_t>(number)];
        const auto kind = state ? engine::modulatorKindFor(state->kindId) : std::nullopt;
        if (!kind) {
            bank.remove(number);
            continue;
        }
        if (bank.kindAt(number) != kind) {
            bank.add(number, *kind);
        }
        const auto parameters = engine::descriptionOf(*kind).parameters;
        for (std::size_t i = 0; i < parameters.size(); ++i) {
            const auto saved = state->parameters.find(parameters[i].id);
            bank.setParameter(
                number,
                static_cast<int>(i),
                saved != state->parameters.end() ? saved->second : parameters[i].defaultValue
            );
        }
    }
}

void applyModulation(
    engine::UnitSlot& slot,
    const UnitState& state,
    const engine::ModulatorBank& bank,
    TargetCounts& targetCounts
) {
    const auto parameters = slot.description().parameters;
    for (int index = 0; index < slot.switchIndex(); ++index) {
        const auto& parameter = parameters[static_cast<std::size_t>(index)];
        const auto saved = state.modulation.find(parameter.id);
        const bool isMovable = saved != state.modulation.end() && engine::canBeModulated(parameter);
        for (int number = 0; number < engine::numModulators; ++number) {
            std::optional<float> amount;
            auto& count = targetCounts[static_cast<std::size_t>(number)];
            if (isMovable && bank.kindAt(number) && count < maximumModulatorTargets) {
                const auto found = saved->second.find(number);
                if (found != saved->second.end()) {
                    amount = found->second;
                    ++count;
                }
            }
            slot.setModulation(index, number, amount);
        }
    }
}

} // namespace valtor::model
