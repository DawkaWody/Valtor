#include "ui/units/ParameterEdits.h"

#include "engine/core/ParameterPosition.h"

#include <utility>

namespace valtor::ui {

ParameterEdits::ParameterEdits(
    model::RigController& rigController,
    AutomationHost* automationHost,
    const model::UnitInfo& unit,
    std::function<void()> onFinished
)
    : rig(rigController)
    , automation(automationHost)
    , unitId(unit.instanceId)
    , unitDescription(*unit.description)
    , automationSlots(unit.automationSlots)
    , finished(std::move(onFinished)) {}

void ParameterEdits::begin(int index) const {
    if (const int slot = automationSlot(index); slot != engine::noAutomationSlot) {
        automation->beginMove(slot);
    }
}

void ParameterEdits::change(int index, float value) const {
    rig.setParameter(unitId, index, value);
    if (const int slot = automationSlot(index); slot != engine::noAutomationSlot) {
        automation->move(slot, engine::positionOfValue(description(index), value));
    }
}

void ParameterEdits::end(int index) const {
    if (const int slot = automationSlot(index); slot != engine::noAutomationSlot) {
        automation->endMove(slot);
    }
    if (finished) {
        finished();
    }
}

void ParameterEdits::set(int index, float value) const {
    begin(index);
    change(index, value);
    end(index);
}

int ParameterEdits::automationSlot(int index) const {
    return automation == nullptr ? engine::noAutomationSlot
                                 : automationSlots.at(static_cast<std::size_t>(index));
}

const engine::ParameterDescription& ParameterEdits::description(int index) const {
    return unitDescription.parameters[static_cast<std::size_t>(index)];
}

} // namespace valtor::ui
