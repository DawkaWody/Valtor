#include "model/variations/Variation.h"

#include <string_view>
#include <utility>

namespace valtor::model {

namespace {

void applyChange(UnitState& unit, int scene, const ControlChange& change) {
    const std::string_view id = change.knob != nullptr ? change.knob->id : UnitState::switchId;
    if (unit.automation.contains(id)) {
        return;
    }
    const auto later = unit.laterScenes.find(scene);
    const bool isLater = later != unit.laterScenes.end();
    if (change.knob == nullptr) {
        bool& isBypassed = isLater ? later->second.isBypassed : unit.isBypassed;
        if (isBypassed == (change.before == 0.0F)) {
            isBypassed = change.after == 0.0F;
        }
        return;
    }
    auto& knobs = isLater ? later->second.parameters : unit.parameters;
    const auto knob = knobs.find(id);
    if (knob != knobs.end() && knob->second == change.before) {
        knob->second = change.after;
    }
}

} // namespace

std::vector<ControlChange> reversed(std::vector<ControlChange> changes) {
    for (auto& change : changes) {
        std::swap(change.before, change.after);
    }
    return changes;
}

void applyChanges(RigSnapshot& rig, int scene, const std::vector<ControlChange>& changes) {
    forEachUnit(rig, [&](SnapshotUnit& unit) {
        for (const auto& change : changes) {
            if (change.unit == unit.instanceId) {
                applyChange(unit.state, scene, change);
            }
        }
    });
}

} // namespace valtor::model
