#include "model/rig/SlotSettings.h"

#include <string>

namespace valtor::model {

namespace {

/// The id under which a knob, or the switch after the last knob, is saved.
std::string controlId(const engine::UnitDescription& description, int index) {
    const auto position = static_cast<std::size_t>(index);
    return position < description.parameters.size()
               ? std::string{description.parameters[position].id}
               : UnitState::switchId;
}

} // namespace

UnitState settingsOf(const engine::UnitSlot& slot) {
    const auto& description = slot.description();
    UnitState state{
        .unitId = std::string{description.id},
        .isBypassed = slot.isBypassed(),
        .parameters = {},
        .file = {},
    };
    for (int i = 0; i <= slot.switchIndex(); ++i) {
        const auto id = controlId(description, i);
        if (i < slot.switchIndex()) {
            state.parameters.emplace(id, slot.parameter(i));
        }
        if (slot.automationSlot(i) != engine::noAutomationSlot) {
            state.automation.emplace(id, slot.automationSlot(i));
        }
    }
    return state;
}

void applySettings(engine::UnitSlot& slot, const UnitState& state) {
    slot.setBypassed(state.isBypassed);
    for (int i = 0; i < slot.switchIndex(); ++i) {
        const auto saved = state.parameters.find(controlId(slot.description(), i));
        if (saved != state.parameters.end()) {
            slot.setParameter(i, saved->second);
        }
    }
}

void applyAutomation(
    engine::UnitSlot& slot, const UnitState& state, std::set<int>& usedAutomationSlots
) {
    for (int i = 0; i <= slot.switchIndex(); ++i) {
        const auto saved = state.automation.find(controlId(slot.description(), i));
        const int wanted =
            saved == state.automation.end() ? engine::noAutomationSlot : saved->second;
        const bool isUsable = wanted >= 0 && wanted < engine::numAutomationSlots &&
                              usedAutomationSlots.insert(wanted).second;
        slot.setAutomationSlot(i, isUsable ? wanted : engine::noAutomationSlot);
    }
}

void copySettings(const engine::UnitSlot& source, engine::UnitSlot& destination) {
    applySettings(destination, settingsOf(source));
    for (int i = 0; i <= source.switchIndex(); ++i) {
        destination.setAutomationSlot(i, source.automationSlot(i));
    }
}

} // namespace valtor::model
