#pragma once

#include "engine/core/UnitDescription.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace valtor::engine {

/// The clipping diodes to choose from. The order is saved in presets and never changes.
enum class DiodeKind { silicon, led, germanium };
inline constexpr std::size_t numDiodeKinds = 3;

/// Two equal diodes in opposite directions, by Shockley's equation:
/// current = 2 * saturation current * sinh(voltage / slope)
struct DiodePair {
    double saturationAmperes;
    /// Ideality factor times the thermal voltage. Small values clip abruptly.
    double slopeVolts;
};

/// Thermal voltage at room temperature.
inline constexpr double thermalVolts = 0.02585;

/// In the order of DiodeKind.
inline constexpr std::array<DiodePair, numDiodeKinds> diodePairs{{
    // 1N4148 values from the diode maker Nexperia's SPICE model.
    {.saturationAmperes = 4.352e-9, .slopeVolts = 1.906 * thermalVolts},
    // Our fit to a common red LED, which drops about 2 V at 20 mA, with the ideality
    // factor of 2 that is typical of LEDs.
    {.saturationAmperes = 3.2e-19, .slopeVolts = 2.0 * thermalVolts},
    // Our estimate for a germanium point-contact diode, which drops about 0.25 V at 1 mA
    // and has a soft knee. Its series resistance is left out.
    {.saturationAmperes = 2.6e-6, .slopeVolts = 1.6 * thermalVolts},
}};

[[nodiscard]] constexpr const DiodePair& diodePair(DiodeKind kind) noexcept {
    return diodePairs[static_cast<std::size_t>(kind)];
}

inline constexpr std::array<std::string_view, numDiodeKinds> diodeNames{
    "Silicon", "LED", "Germanium"
};

/// The list that lets the user choose, with silicon as in the original circuits.
inline constexpr ParameterDescription diodeParameter{
    .id = "diodes",
    .name = "Diodes",
    .unitOfMeasure = "",
    .minimum = 0.0F,
    .maximum = static_cast<float>(numDiodeKinds - 1),
    .defaultValue = static_cast<float>(DiodeKind::silicon),
    .choices = diodeNames,
    .group = ParameterGroup::components,
};

} // namespace valtor::engine
