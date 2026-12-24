#pragma once

#include "engine/core/SceneSelection.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace valtor::model {

/// The names of a rig's scenes and which one plays. The settings are saved with
/// each unit.
struct SceneList {
    /// The name may be empty text. Nothing means that the scene was never used.
    /// The first scene is always in use.
    std::array<std::optional<std::string>, engine::numScenes> names{std::string{}};
    int selected = 0;

    [[nodiscard]] bool isUsed(int scene) const;

    bool operator==(const SceneList&) const = default;
};

/// Shortens a name in UTF-8 and leaves out line breaks and other control characters.
[[nodiscard]] std::string cleanSceneName(std::string_view name);

} // namespace valtor::model
