#pragma once

#include "engine/core/Routing.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace valtor::model {

/// The saved settings of one unit.
struct UnitState {
    /// The id of the on/off switch. No knob can have it.
    static constexpr auto switchId = "$on";

    std::string unitId;
    bool isBypassed = false;
    std::map<std::string, float, std::less<>> parameters;
    /// The loaded file in UTF-8, or empty for the built-in sound.
    std::string file;
    /// The DAW automation slot of each assigned knob, or of the switch, by id.
    std::map<std::string, int, std::less<>> automation{};

    bool operator==(const UnitState&) const = default;
};

/// Identifies a unit in the rig for as long as it exists. Never saved.
using InstanceId = int;

/// The saved units of a rig and how they are connected.
using RigUnits = engine::Routing<UnitState>;

struct SnapshotUnit {
    InstanceId instanceId = 0;
    UnitState state;

    bool operator==(const SnapshotUnit&) const = default;
};

/// The units at one moment, for undo. It remembers which unit is which, so that
/// going back leaves the others playing.
using RigSnapshot = engine::Routing<SnapshotUnit>;

/// Everything needed to restore a sound.
struct RigState {
    float inputLevelDb = 0.0F;
    float outputLevelDb = 0.0F;
    RigUnits units;

    bool operator==(const RigState&) const = default;
};

[[nodiscard]] std::string toJson(const RigState& state);

/// Reads a saved rig. Missing values get their default. Levels out of range are
/// clamped here, unit parameters when the rig is loaded. Returns nothing if the
/// text is damaged or was written by a newer, incompatible version.
[[nodiscard]] std::optional<RigState> rigStateFromJson(std::string_view text);

} // namespace valtor::model
