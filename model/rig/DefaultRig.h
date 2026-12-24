#pragma once

#include "model/rig/RigState.h"

namespace valtor::model {

/// The rig a new user hears first: a clean amp with room, and an overdrive and
/// a delay ready to switch on.
[[nodiscard]] RigState defaultRig();

} // namespace valtor::model
