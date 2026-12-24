#pragma once

#include "engine/core/Routing.h"
#include "model/rig/SceneList.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace valtor::model {

/// What a scene remembers of one unit.
struct SceneSettings {
    bool isBypassed = false;
    std::map<std::string, float, std::less<>> parameters;

    bool operator==(const SceneSettings&) const = default;
};

/// The saved settings of one unit. The switch and knobs are those of the first
/// scene.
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
    /// The settings in the other scenes in use, by position from 1. A scene that
    /// is missing here has the settings of the first.
    std::map<int, SceneSettings> laterScenes{};

    bool operator==(const UnitState&) const = default;
};

/// Identifies a unit in the rig for as long as it exists. Never saved.
using InstanceId = int;

/// The saved units of a rig, how they are connected, and its scenes.
struct RigUnits : engine::Routing<UnitState> {
    using Routing::Routing;

    SceneList scenes;

    bool operator==(const RigUnits&) const = default;
};

struct SnapshotUnit {
    InstanceId instanceId = 0;
    UnitState state;

    bool operator==(const SnapshotUnit&) const = default;
};

/// The units at one moment, for undo. It remembers which unit is which, so that
/// going back leaves the others playing.
struct RigSnapshot : engine::Routing<SnapshotUnit> {
    using Routing::Routing;

    SceneList scenes;

    bool operator==(const RigSnapshot&) const = default;
};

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
