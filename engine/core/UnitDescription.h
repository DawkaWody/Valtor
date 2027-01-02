#pragma once

#include "engine/core/UnitFile.h"

#include <span>
#include <string_view>

namespace valtor::engine {

enum class UnitCategory {
    amp,
    cabinet,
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

/// How a knob spreads its range. Frequencies and times feel right when logarithmic.
enum class ParameterScale {
    linear,
    logarithmic,
};

/// Where the editor shows a knob or switch.
enum class ParameterGroup {
    frontPanel,
    /// Parts inside the unit, which are changed less often.
    components,
};

/// Describes one knob or switch. The id is stored in presets and never changes.
struct ParameterDescription {
    std::string_view id;
    std::string_view name;
    std::string_view unitOfMeasure;
    float minimum;
    float maximum;
    float defaultValue;
    ParameterScale scale = ParameterScale::linear;
    /// Names of the values 0, 1, 2 and so on, for a switch or a list. Values in
    /// between, which automation can send, count as the nearest one.
    std::span<const std::string_view> choices = {};
    ParameterGroup group = ParameterGroup::frontPanel;
};

/// Everything the browser, editor and presets need to know about a unit.
/// The id is stored in presets and never changes.
/// Descriptions have static storage, so pointers to them stay valid.
struct UnitDescription {
    std::string_view id;
    std::string_view name;
    UnitCategory category;
    std::string_view soundHint;
    std::string_view circuitHint;
    std::span<const std::string_view> tags;
    std::span<const ParameterDescription> parameters;
    /// True if the unit can turn a mono signal into stereo.
    bool makesStereo = false;
    FileKind fileKind = FileKind::none;
    /// The longest silence before another echo may come. More than zero means
    /// that echoes ring out after the unit is switched off.
    float longestEchoGapSeconds = 0.0F;
};

} // namespace valtor::engine
