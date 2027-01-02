#pragma once

#include "engine/modulators/ModulatorDescription.h"

#include <array>
#include <map>
#include <optional>
#include <string>

namespace valtor::model {

/// The saved settings of one modulator. Which knobs it moves is saved with the units.
struct ModulatorState {
    std::string kindId;
    std::map<std::string, float, std::less<>> parameters;

    bool operator==(const ModulatorState&) const = default;
};

/// The modulators of a rig by number. They keep their number when another one is
/// removed, which leaves an empty place.
using ModulatorList = std::array<std::optional<ModulatorState>, engine::numModulators>;

} // namespace valtor::model
