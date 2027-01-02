#pragma once

#include "engine/core/UnitDescription.h"
#include "model/rig/RigController.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace valtor::model {

/// An amp that the user built or changed, with a name. The cabinet is a unit of its own
/// and not part of it.
struct SavedAmp {
    std::string name;
    std::string unitId;
    std::map<std::string, float, std::less<>> parameters;

    bool operator==(const SavedAmp&) const = default;
};

/// Only amps whose parts can be changed are worth saving.
[[nodiscard]] bool canBeSaved(const engine::UnitDescription& unit);

/// The amp as it sounds now, in the scene that plays.
[[nodiscard]] SavedAmp savedAmpFrom(const UnitInfo& unit, std::string name);

/// For adding the amp to a rig.
[[nodiscard]] UnitState unitStateOf(const SavedAmp& amp);

[[nodiscard]] std::string toJson(const SavedAmp& amp);

/// Returns nothing if the text is damaged, unnamed or from a newer version, or if Valtor
/// has no such amp. Values are checked when the amp is added to a rig.
[[nodiscard]] std::optional<SavedAmp> savedAmpFromJson(std::string_view text);

} // namespace valtor::model
