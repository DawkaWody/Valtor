#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <memory>

namespace valtor::standalone {

/// Where the app keeps its settings: ~/.config/valtor on Linux, or inside
/// XDG_CONFIG_HOME if that is set, and %APPDATA%\Valtor on Windows.
[[nodiscard]] juce::File settingsLocation();

/// Opens the settings. They are saved when the result is destroyed.
[[nodiscard]] std::unique_ptr<juce::PropertiesFile> openSettings();

} // namespace valtor::standalone
