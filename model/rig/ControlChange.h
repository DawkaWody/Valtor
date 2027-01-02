#pragma once

#include "engine/core/UnitDescription.h"
#include "model/rig/RigState.h"

namespace valtor::model {

/// Moves one knob or switch of a unit from one value to another.
struct ControlChange {
    InstanceId unit = 0;
    /// The position of the knob, or the one after the last knob for the on/off switch.
    int control = 0;
    /// The knob, or nothing for the on/off switch.
    const engine::ParameterDescription* knob = nullptr;
    /// For the on/off switch, 1 is on and 0 is off.
    float before = 0.0F;
    float after = 0.0F;

    bool operator==(const ControlChange&) const = default;
};

} // namespace valtor::model
