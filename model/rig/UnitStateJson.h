#pragma once

#include "model/rig/RigState.h"

#include <nlohmann/json.hpp>

/// The part of the file format shared by rigs and presets. Used only inside model.
namespace valtor::model {

/// Adds the units, splits and scenes to a JSON object.
void writeUnits(nlohmann::json& json, const RigUnits& units);

/// Reads them from an object, which has no splits or scenes in older formats.
/// Leaves out whatever is damaged. Settings are checked when the rig is loaded.
[[nodiscard]] RigUnits readUnits(const nlohmann::json& json);

} // namespace valtor::model
