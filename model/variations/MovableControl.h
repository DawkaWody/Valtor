#pragma once

#include "model/rig/RigController.h"
#include "model/variations/ControlRole.h"
#include "model/variations/RandomSequence.h"
#include "model/variations/Variation.h"

#include <optional>
#include <span>
#include <vector>

namespace valtor::model {

/// A knob or switch that a variation may move.
struct MovableControl {
    InstanceId unit = 0;
    int control = 0;
    /// Nothing for the on/off switch of a unit.
    const engine::ParameterDescription* knob = nullptr;
    ControlRole role = ControlRole::shaping;
    float value = 0.0F;

    /// A change to another value.
    [[nodiscard]] ControlChange changeTo(float newValue) const;
};

/// Everything the limits allow to move. Leaves out what the DAW moves, what belongs to
/// units that are off, and what doesn't shape the sound.
[[nodiscard]] std::vector<MovableControl>
movableControls(std::span<const UnitInfo> units, const VariationLimits& limits);

/// A random new setting near the present one. Returns nothing if there is none within
/// reach.
[[nodiscard]] std::optional<ControlChange>
randomMove(const MovableControl& control, float reach, RandomSequence& random);

/// The biggest move within reach, for finding out if a knob can be heard at all.
[[nodiscard]] ControlChange farthestMove(const MovableControl& knob, float reach);

} // namespace valtor::model
