#include "plugin/UserDataFolder.h"

#include <juce_core/juce_core.h>

namespace valtor::plugin {

namespace {

#if !JUCE_WINDOWS
/// The folder named by a variable, if that is a full path, or else the usual one.
juce::File folderFrom(const char* variable, const char* usualFolder) {
    const auto configured = juce::SystemStats::getEnvironmentVariable(variable, {});
    const auto base =
        juce::File::isAbsolutePath(configured) ? juce::File{configured} : juce::File{usualFolder};
    return base.getChildFile("valtor");
}
#endif

juce::File dataFolder() {
#if JUCE_WINDOWS
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Valtor");
#else
    return folderFrom("XDG_DATA_HOME", "~/.local/share");
#endif
}

juce::File settingsFolder() {
#if JUCE_WINDOWS
    return dataFolder();
#else
    return folderFrom("XDG_CONFIG_HOME", "~/.config");
#endif
}

std::filesystem::path pathOf(const juce::File& folder) {
    const auto text = folder.getFullPathName().toStdString();
    return std::u8string{text.begin(), text.end()};
}

} // namespace

std::filesystem::path userDataFolder() {
    return pathOf(dataFolder());
}

std::filesystem::path userSettingsFolder() {
    return pathOf(settingsFolder());
}

} // namespace valtor::plugin
