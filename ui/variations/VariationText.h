#pragma once

#include "model/rig/RigController.h"
#include "model/variations/Variation.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace valtor::ui {

/// Lists what a variation changes, unit by unit in playing order.
[[nodiscard]] juce::String
textFor(const model::Variation& variation, const std::vector<model::UnitInfo>& units);

} // namespace valtor::ui
