#pragma once

/// Names of the fixed plugin parameters. DAW projects store them, so they never
/// change after release.
namespace valtor::model::parameter_ids {

inline constexpr auto inputLevel = "inputLevel";
inline constexpr auto outputLevel = "outputLevel";
inline constexpr auto scene = "scene"; // From 1 to the number of scenes.

} // namespace valtor::model::parameter_ids
