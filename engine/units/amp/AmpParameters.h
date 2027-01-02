#pragma once

#include "engine/amp/AmpCircuit.h"
#include "engine/core/UnitDescription.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

/// The knobs and component lists that amps have in common.
namespace valtor::engine::amp_parameters {

[[nodiscard]] constexpr ParameterDescription
knob(std::string_view id, std::string_view name, float defaultValue) noexcept {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "",
        .minimum = 0.0F,
        .maximum = 10.0F,
        .defaultValue = defaultValue,
    };
}

// The names are in the order of the enums that they belong to.
inline constexpr std::array<std::string_view, numPreampKinds> preampNames{
    "Clean", "Crunch", "High gain"
};
inline constexpr std::array<std::string_view, numPreampTubes> preampTubeNames{
    "12AX7", "12AT7", "12AU7"
};
inline constexpr std::array<std::string_view, numToneStackKinds> toneStackNames{
    "American", "British", "Shelving"
};
inline constexpr std::array<std::string_view, numPowerTubes> powerTubeNames{
    "6L6", "EL34", "6V6", "EL84", "KT88"
};
inline constexpr std::array<std::string_view, numTransformerKinds> transformerNames{
    "Full range", "Vintage", "Small"
};

template <typename Choice>
[[nodiscard]] constexpr ParameterDescription component(
    std::string_view id,
    std::string_view name,
    std::span<const std::string_view> names,
    Choice defaultChoice
) noexcept {
    return {
        .id = id,
        .name = name,
        .unitOfMeasure = "",
        .minimum = 0.0F,
        .maximum = static_cast<float>(names.size() - 1),
        .defaultValue = static_cast<float>(defaultChoice),
        .choices = names,
        .group = ParameterGroup::components,
    };
}

[[nodiscard]] constexpr ParameterDescription preamp(PreampKind defaultKind) noexcept {
    return component("preamp", "Preamp", preampNames, defaultKind);
}

[[nodiscard]] constexpr ParameterDescription preampTube(PreampTube defaultTube) noexcept {
    return component("preampTube", "Preamp tubes", preampTubeNames, defaultTube);
}

[[nodiscard]] constexpr ParameterDescription toneStack(ToneStackKind defaultKind) noexcept {
    return component("toneStack", "Tone stack", toneStackNames, defaultKind);
}

[[nodiscard]] constexpr ParameterDescription powerTube(PowerTube defaultTube) noexcept {
    return component("powerTube", "Power tubes", powerTubeNames, defaultTube);
}

[[nodiscard]] constexpr ParameterDescription transformer(TransformerKind defaultKind) noexcept {
    return component("transformer", "Transformer", transformerNames, defaultKind);
}

/// From cold, with a gap between the two halves of a wave, to hot.
[[nodiscard]] constexpr ParameterDescription bias() noexcept {
    auto description = knob("bias", "Bias", 5.0F);
    description.group = ParameterGroup::components;
    return description;
}

/// How far the supply gives way to loud notes.
[[nodiscard]] constexpr ParameterDescription sag() noexcept {
    auto description = knob("sag", "Sag", 5.0F);
    description.group = ParameterGroup::components;
    return description;
}

} // namespace valtor::engine::amp_parameters
