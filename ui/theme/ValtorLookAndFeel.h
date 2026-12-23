#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::ui {

/// Applies the Valtor theme to standard JUCE components.
class ValtorLookAndFeel : public juce::LookAndFeel_V4 {
public:
    ValtorLookAndFeel();
};

} // namespace valtor::ui
