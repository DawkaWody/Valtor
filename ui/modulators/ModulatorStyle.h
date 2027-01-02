#pragma once

#include "model/rig/RigController.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::ui {

/// How a modulator is called everywhere in the interface, such as "2 LFO".
[[nodiscard]] juce::String nameOfModulator(int number, engine::ModulatorKind kind);

/// The same for narrow places, such as "2 Env".
[[nodiscard]] juce::String shortNameOfModulator(int number, engine::ModulatorKind kind);

/// The unit and knob that a modulator moves, such as "Room Reverb: Mix".
[[nodiscard]] juce::String nameOfTarget(const model::UnitInfo& unit, std::size_t knob);

/// How far a modulator moves a knob at first. Enough to be heard at once.
inline constexpr float usualModulationAmount = 0.25F;

} // namespace valtor::ui
