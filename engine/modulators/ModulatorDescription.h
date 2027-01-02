#pragma once

#include "engine/core/UnitDescription.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace valtor::engine {

/// The number of modulators that a rig can have.
inline constexpr int numModulators = 8;
inline constexpr int maximumSequencerSteps = 16;

enum class ModulatorKind : std::uint8_t { lfo, envelopeFollower, stepSequencer };

inline constexpr int numModulatorKinds = 3;

enum class LfoShape : std::uint8_t { sine, triangle, rampUp, rampDown, square, random };

// The positions of the settings in the descriptions.
struct LfoSetting {
    enum Index : int { shape, sync, rate, length, phase };
};

struct EnvelopeSetting {
    enum Index : int { sensitivity, attack, release };
};

struct SequencerSetting {
    /// The level of the first step is followed by those of the other steps.
    enum Index : int { steps, sync, rate, length, glide, firstLevel };
};

/// What the browser of modulators, their editor and presets need to know about a
/// kind of modulator. Ids are stored in presets and never change.
struct ModulatorDescription {
    std::string_view id;
    std::string_view name;
    std::string_view hint;
    std::span<const ParameterDescription> parameters;
};

[[nodiscard]] const ModulatorDescription& descriptionOf(ModulatorKind kind) noexcept;

/// Returns nothing for an unknown id.
[[nodiscard]] std::optional<ModulatorKind> modulatorKindFor(std::string_view id) noexcept;

/// The number of beats that a choice of the "length" setting lasts. A beat is a
/// quarter note.
[[nodiscard]] double beatsOfLength(int choice) noexcept;

/// Modulators move knobs, but no switches and lists.
[[nodiscard]] inline bool canBeModulated(const ParameterDescription& parameter) noexcept {
    return parameter.choices.empty();
}

} // namespace valtor::engine
