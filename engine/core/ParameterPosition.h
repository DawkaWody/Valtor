#pragma once

#include "engine/core/UnitDescription.h"

#include <algorithm>
#include <cmath>

namespace valtor::engine {

/// The value of a knob turned to a position from 0 to 1.
[[nodiscard]] inline float
valueAtPosition(const ParameterDescription& parameter, float position) noexcept {
    const float safe = std::clamp(position, 0.0F, 1.0F);
    const float value =
        parameter.scale == ParameterScale::logarithmic
            ? parameter.minimum * std::pow(parameter.maximum / parameter.minimum, safe)
            : std::lerp(parameter.minimum, parameter.maximum, safe);
    return std::clamp(value, parameter.minimum, parameter.maximum);
}

/// How far a knob is turned, from 0 to 1, to give a value.
[[nodiscard]] inline float
positionOfValue(const ParameterDescription& parameter, float value) noexcept {
    const float safe = std::clamp(value, parameter.minimum, parameter.maximum);
    return parameter.scale == ParameterScale::logarithmic
               ? std::log(safe / parameter.minimum) /
                     std::log(parameter.maximum / parameter.minimum)
               : (safe - parameter.minimum) / (parameter.maximum - parameter.minimum);
}

/// The value of a knob that is moved by a share of its travel, from -1 to 1, as far
/// as its range allows. Without a movement the value stays exactly the same.
[[nodiscard]] inline float
movedValue(const ParameterDescription& parameter, float value, float movement) noexcept {
    return movement == 0.0F
               ? value
               : valueAtPosition(parameter, positionOfValue(parameter, value) + movement);
}

} // namespace valtor::engine
