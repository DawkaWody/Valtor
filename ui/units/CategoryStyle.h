#pragma once

#include "engine/core/UnitDescription.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::ui {

/// How a kind of unit is named and coloured throughout the interface.
struct CategoryStyle {
    juce::String name;
    juce::Colour colour;
};

[[nodiscard]] CategoryStyle styleFor(engine::UnitCategory category);

/// Translates text that comes from a unit description.
[[nodiscard]] juce::String translated(std::string_view text);

} // namespace valtor::ui
