#pragma once

#include <filesystem>

namespace valtor::plugin {

/// Where presets and favourites are kept: ~/.local/share/valtor on Linux, or
/// inside XDG_DATA_HOME if that is set, and %APPDATA%\Valtor on Windows.
[[nodiscard]] std::filesystem::path userDataFolder();

} // namespace valtor::plugin
