#pragma once

#include "engine/core/UnitSlot.h"
#include "engine/modulators/ModulatorBank.h"
#include "model/rig/ModulatorList.h"
#include "model/rig/RigState.h"

#include <array>

/// Moves modulators between the running rig and their saved form.
namespace valtor::model {

/// The number of knobs that one modulator can move.
inline constexpr int maximumModulatorTargets = 16;

/// The number of knobs that each modulator moves.
using TargetCounts = std::array<int, engine::numModulators>;

[[nodiscard]] ModulatorList modulatorsOf(const engine::ModulatorBank& bank);

/// Leaves out kinds that this version doesn't know. Values are clamped, and missing
/// ones get their default.
void applyModulators(engine::ModulatorBank& bank, const ModulatorList& modulators);

/// Lets the modulators of the bank move the knobs of a unit as saved. Leaves out
/// whatever a damaged file may ask for: modulators that don't exist, unknown knobs,
/// switches, and more knobs than a modulator can move. Adds to the counts.
void applyModulation(
    engine::UnitSlot& slot,
    const UnitState& state,
    const engine::ModulatorBank& bank,
    TargetCounts& targetCounts
);

} // namespace valtor::model
