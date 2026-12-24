#pragma once

#include "model/rig/RigState.h"

#include <nlohmann/json.hpp>

#include <vector>

/// The part of the file format shared by rigs and presets. Used only inside model.
namespace valtor::model {

[[nodiscard]] nlohmann::json unitsToJson(const std::vector<UnitState>& units);

/// Leaves out damaged units. Anything that isn't a list gives an empty rig.
[[nodiscard]] std::vector<UnitState> unitsFromJson(const nlohmann::json& list);

} // namespace valtor::model
