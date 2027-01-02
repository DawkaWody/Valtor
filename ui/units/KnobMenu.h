#pragma once

#include "ui/units/ParameterEdits.h"
#include "ui/units/ParameterKnob.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::ui {

/// What can move a knob besides the user: the DAW and modulators, with a tick at
/// those that do. Choosing one starts or ends it.
[[nodiscard]] juce::PopupMenu makeKnobMenu(const ParameterEdits& edits, int index);

/// Opens this menu with a right-click or Shift+F10. The knob must not outlive what
/// the edits refer to.
void connectKnobMenu(ParameterKnob& knob, const ParameterEdits& edits, int index);

} // namespace valtor::ui
