#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace valtor::model {

/// Everything needed to restore a sound.
struct RigState {
    float inputLevelDb = 0.0F;
    float outputLevelDb = 0.0F;

    bool operator==(const RigState&) const = default;
};

[[nodiscard]] std::string toJson(const RigState& state);

/// Reads a saved rig. Missing values get their default and values out of range
/// are clamped. Returns nothing if the text is damaged or was written by a
/// newer, incompatible version.
[[nodiscard]] std::optional<RigState> rigStateFromJson(std::string_view text);

} // namespace valtor::model
