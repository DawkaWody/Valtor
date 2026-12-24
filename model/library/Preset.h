#pragma once

#include "model/rig/RigState.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::model {

/// A named sound. The input and output levels aren't part of it, because they
/// belong to the user's guitar and speakers.
struct Preset {
    std::string name;
    std::vector<std::string> tags;
    std::vector<UnitState> units;

    bool operator==(const Preset&) const = default;
};

[[nodiscard]] std::string toJson(const Preset& preset);

/// Returns nothing if the text is damaged, unnamed or from a newer version.
[[nodiscard]] std::optional<Preset> presetFromJson(std::string_view text);

} // namespace valtor::model
