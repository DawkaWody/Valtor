#include "ui/units/ParameterEdits.h"

#include "engine/core/ParameterPosition.h"
#include "ui/modulators/ModulatorStyle.h"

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
    finish();
}

void ParameterEdits::finish() const {
    if (finished) {
        finished();
    }
}

void ParameterEdits::set(int index, float value) const {
    begin(index);
    change(index, value);
    end(index);
}

void ParameterEdits::toggleAutomation(int index) const {
    if (automationSlots.at(static_cast<std::size_t>(index)) != engine::noAutomationSlot) {
        rig.clearAutomation(unitId, index);
    } else {
        rig.assignAutomation(unitId, index);
    }
    finish();
}

std::vector<model::ModulatorInfo> ParameterEdits::modulators() const {
    return rig.modulators();
}

bool ParameterEdits::isModulatedBy(int index, int modulator) const {
    for (const auto& unit : rig.units()) {
        if (unit.instanceId == unitId) {
            return unit.modulation.at(static_cast<std::size_t>(index))
                .amounts.at(static_cast<std::size_t>(modulator))
                .has_value();
        }
    }
    return false;
}

void ParameterEdits::toggleModulation(int index, int modulator) const {
    if (isModulatedBy(index, modulator)) {
        rig.clearModulation(unitId, index, modulator);
    } else {
        rig.setModulation(unitId, index, modulator, usualModulationAmount);
    }
    finish();
}

void ParameterEdits::addModulator(int index, engine::ModulatorKind kind) const {
    if (const auto modulator = rig.addModulator(kind)) {
        rig.setModulation(unitId, index, *modulator, usualModulationAmount);
        finish();
    }
}

int ParameterEdits::automationSlot(int index) const {
    return automation == nullptr ? engine::noAutomationSlot
                                 : automationSlots.at(static_cast<std::size_t>(index));
}

const engine::ParameterDescription& ParameterEdits::description(int index) const {
    return unitDescription.parameters[static_cast<std::size_t>(index)];
}

} // namespace valtor::ui
