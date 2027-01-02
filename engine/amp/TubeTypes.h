#pragma once

#include <array>
#include <cstddef>

namespace valtor::engine {

/// The preamp tubes to choose from. The order is saved in presets and never changes.
enum class PreampTube { tube12ax7, tube12at7, tube12au7 };
inline constexpr std::size_t numPreampTubes = 3;

/// The power tubes to choose from. The order is saved in presets and never changes.
enum class PowerTube { tube6l6, el34, tube6v6, el84, kt88 };
inline constexpr std::size_t numPowerTubes = 5;

/// A triode in Norman Koren's equation ("Improved vacuum tube models for SPICE
/// simulations", 1996, https://www.normankoren.com/Audio/).
struct TriodeModel {
    /// The largest possible voltage gain.
    double mu;
    double exponent;
    double kg1;
    double kp;
    double kvb;
    /// The tube is off for grid voltages below this one.
    double cutoffVolts;
};

/// A pentode or beam tube in Koren's equation, with the working point of a pair of them
/// in a typical push-pull amp.
struct PowerTubeModel {
    double mu;
    double exponent;
    double kg1;
    double kp;
    double kvb;
    double supplyVolts;
    double biasVolts;
    /// Load seen by one tube: a quarter of the transformer's load between plates.
    double loadOhms;
    /// How far the grids swing compared with those of a pair of 6L6, for the same sound
    /// from the preamp. Less than 1 for sensitive tubes.
    double gridShare;
    /// Loudest output compared with a pair of 6L6.
    double powerShare;
};

/// Koren's own parameters for all three. In the order of PreampTube.
inline constexpr std::array<TriodeModel, numPreampTubes> triodeModels{{
    {.mu = 100.0, .exponent = 1.4, .kg1 = 1060.0, .kp = 600.0, .kvb = 300.0, .cutoffVolts = -8.0},
    {.mu = 60.0, .exponent = 1.35, .kg1 = 460.0, .kp = 300.0, .kvb = 300.0, .cutoffVolts = -12.0},
    {.mu = 21.5, .exponent = 1.3, .kg1 = 1180.0, .kp = 84.0, .kvb = 300.0, .cutoffVolts = -30.0},
}};

[[nodiscard]] constexpr const TriodeModel& modelOf(PreampTube tube) noexcept {
    return triodeModels[static_cast<std::size_t>(tube)];
}

/// 6L6, EL34 and KT88 have Koren's own parameters. Those of 6V6 and EL84 are in common
/// use for his equation. A test compares all of them with the plate currents that data
/// sheets give for typical operation. Supply, bias and load are rounded values for class
/// AB, and for EL84 close to class A.
///
/// The last two values are our estimates. Small tubes give less power, which real amps
/// show as an earlier breakup at the same volume. The true range of 15 to 100 W would
/// make the amps too unequal in level, so the differences are about half as large in dB.
///
/// In the order of PowerTube.
inline constexpr std::array<PowerTubeModel, numPowerTubes> powerTubeModels{{
    {.mu = 8.7,
     .exponent = 1.35,
     .kg1 = 1460.0,
     .kp = 48.0,
     .kvb = 12.0,
     .supplyVolts = 400.0,
     .biasVolts = -38.0,
     .loadOhms = 1000.0,
     .gridShare = 1.0,
     .powerShare = 1.0},
    {.mu = 11.0,
     .exponent = 1.35,
     .kg1 = 650.0,
     .kp = 60.0,
     .kvb = 24.0,
     .supplyVolts = 400.0,
     .biasVolts = -36.0,
     .loadOhms = 850.0,
     .gridShare = 1.0,
     .powerShare = 0.9},
    {.mu = 10.7,
     .exponent = 1.31,
     .kg1 = 1672.0,
     .kp = 41.16,
     .kvb = 12.7,
     .supplyVolts = 350.0,
     .biasVolts = -27.0,
     .loadOhms = 2000.0,
     .gridShare = 0.9,
     .powerShare = 0.75},
    {.mu = 21.29,
     .exponent = 1.24,
     .kg1 = 401.7,
     .kp = 111.04,
     .kvb = 17.9,
     .supplyVolts = 300.0,
     .biasVolts = -11.0,
     .loadOhms = 2000.0,
     .gridShare = 0.31,
     .powerShare = 0.7},
    {.mu = 8.8,
     .exponent = 1.35,
     .kg1 = 730.0,
     .kp = 32.0,
     .kvb = 16.0,
     .supplyVolts = 450.0,
     .biasVolts = -58.0,
     .loadOhms = 1000.0,
     .gridShare = 1.2,
     .powerShare = 1.15},
}};

[[nodiscard]] constexpr const PowerTubeModel& modelOf(PowerTube tube) noexcept {
    return powerTubeModels[static_cast<std::size_t>(tube)];
}

} // namespace valtor::engine
