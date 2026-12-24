#include "standalone/SettingsFile.h"

namespace valtor::standalone {

juce::File settingsLocation() {
#if JUCE_WINDOWS
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Valtor/Valtor.settings");
#else
    // JUCE's own choice would be a visible folder in the home directory.
    const auto configured = juce::SystemStats::getEnvironmentVariable("XDG_CONFIG_HOME", {});
    const auto folder =
        juce::File::isAbsolutePath(configured) ? juce::File{configured} : juce::File{"~/.config"};
    return folder.getChildFile("valtor/Valtor.settings");
#endif
}

std::unique_ptr<juce::PropertiesFile> openSettings() {
    return std::make_unique<juce::PropertiesFile>(
        settingsLocation(), juce::PropertiesFile::Options{}
    );
}

} // namespace valtor::standalone
