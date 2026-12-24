#pragma once

#include "model/library/Preset.h"

#include <vector>

namespace valtor::model {

/// The sounds that come with Valtor.
[[nodiscard]] std::vector<Preset> builtInPresets();

} // namespace valtor::model
