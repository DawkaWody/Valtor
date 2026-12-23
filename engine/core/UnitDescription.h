#pragma once

#include <span>
#include <string_view>

namespace valtor::engine {

enum class UnitCategory {
    dynamics,
    drive,
    eq,
    modulation,
    delay,
    reverb,
    pitch,
    filter,
    utility,
};

/// Describes one knob or switch. The id is stored in presets and never changes.
struct ParameterDescription {
    std::string_view id;
    std::string_view name;
    std::string_view unitOfMeasure;
    float minimum;
    float maximum;
    float defaultValue;
};

/// Everything the browser, editor and presets need to know about a unit.
/// The id is stored in presets and never changes.
struct UnitDescription {
    std::string_view id;
    std::string_view name;
    UnitCategory category;
    std::string_view soundHint;
    std::string_view circuitHint;
    std::span<const std::string_view> tags;
    std::span<const ParameterDescription> parameters;
};

} // namespace valtor::engine
