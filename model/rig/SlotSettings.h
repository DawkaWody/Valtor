#pragma once

#include "engine/core/UnitSlot.h"
#include "model/rig/RigState.h"

#include <set>

/// Moves settings between running units and their saved form.
namespace valtor::model {

/// The settings of a unit as they are now, without its file.
[[nodiscard]] UnitState settingsOf(const engine::UnitSlot& slot);

/// Sets the switch and knobs. Values are clamped and unknown knobs ignored.
void applySettings(engine::UnitSlot& slot, const UnitState& state);

/// Assigns automation slots, but none that is out of range or used already, as
/// a damaged file may ask for. Adds the new ones to the used slots.
void applyAutomation(
    engine::UnitSlot& slot, const UnitState& state, std::set<int>& usedAutomationSlots
);

/// Gives a unit all settings of another unit of the same kind.
void copySettings(const engine::UnitSlot& source, engine::UnitSlot& destination);

} // namespace valtor::model
