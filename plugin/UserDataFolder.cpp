#include "plugin/UserDataFolder.h"

#include <juce_core/juce_core.h>

namespace valtor::plugin {

namespace {

juce::File folder() {
#if JUCE_WINDOWS
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Valtor");
#else
    const auto configured = juce::SystemStats::getEnvironmentVariable("XDG_DATA_HOME", {});
    const auto base = juce::File::isAbsolutePath(configured) ? juce::File{configured}
                                                             : juce::File{"~/.local/share"};
    return base.getChildFile("valtor");
#endif
}

} // namespace

std::filesystem::path userDataFolder() {
    const auto text = folder().getFullPathName().toStdString();
    return std::u8string{text.begin(), text.end()};
}

} // namespace valtor::plugin
