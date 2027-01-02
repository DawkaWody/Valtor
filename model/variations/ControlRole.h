#pragma once

#include "engine/core/UnitDescription.h"

#include <cstddef>
#include <vector>

namespace valtor::model {

/// How variations may treat a knob.
enum class ControlRole {
    /// Shapes the sound and may move freely.
    shaping,
    /// Changes loudness, echoes or playing feel a lot, so it moves only a little.
    careful,
    /// The time between echoes, which moves in musical steps to stay in rhythm.
    echoTime,
    /// A list of kinds to choose from.
    choice,
    /// A knob that only says off or on.
    onOff,
    /// Levels and places in the stereo sound, which don't belong to the character. Also
    /// the kind of preamp, because with another one it would be another amp.
    fixed,
};

/// Decides by the description alone, so that new units need nothing extra. It reads
/// the words of a knob's id, because ids never change and aren't translated.
[[nodiscard]] ControlRole
roleOf(const engine::UnitDescription& unit, const engine::ParameterDescription& knob);

/// Whether a knob sets how loud the sound leaves the unit.
[[nodiscard]] bool isOutputLevel(const engine::ParameterDescription& knob);

/// The positions of those knobs in a unit. The ones that change nothing but the level
/// come before the master of an amp, which also drives its power tubes.
[[nodiscard]] std::vector<std::size_t> outputLevelsOf(const engine::UnitDescription& unit);

} // namespace valtor::model
