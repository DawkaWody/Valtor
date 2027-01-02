#pragma once

#include "model/rig/ControlChange.h"
#include "model/rig/RigState.h"

#include <set>
#include <vector>

namespace valtor::model {

/// What the user allows variations to do.
struct VariationLimits {
    /// The farthest a knob may move, as a share of its whole turn.
    float reach = 0.2F;
    /// Whether effects and off/on knobs may be switched.
    bool maySwitch = false;
    /// Units that stay exactly as they are.
    std::set<InstanceId> lockedUnits = {};

    bool operator==(const VariationLimits&) const = default;
};

/// A suggestion: a few changes to the scene in which it was made.
///
/// Modulators could be varied later with a second list of changes here. Everything
/// else only passes variations on.
struct Variation {
    int scene = 0;
    std::vector<ControlChange> changes;

    bool operator==(const Variation&) const = default;
};

/// The changes that take a variation back.
[[nodiscard]] std::vector<ControlChange> reversed(std::vector<ControlChange> changes);

/// Makes the changes in a snapshot instead of a running rig, under the same conditions as
/// RigController::applyChanges().
void applyChanges(RigSnapshot& rig, int scene, const std::vector<ControlChange>& changes);

} // namespace valtor::model
