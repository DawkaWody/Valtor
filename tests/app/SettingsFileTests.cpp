#include "standalone/SettingsFile.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>

using valtor::standalone::openSettings;
using valtor::standalone::settingsLocation;

#if JUCE_LINUX

namespace {

/// Changes XDG_CONFIG_HOME until the end of the test.
class ConfigFolder {
public:
    explicit ConfigFolder(const juce::String& path) {
        setenv("XDG_CONFIG_HOME", path.toRawUTF8(), 1);
    }

    ~ConfigFolder() {
        if (previous.isEmpty()) {
            unsetenv("XDG_CONFIG_HOME");
        } else {
            setenv("XDG_CONFIG_HOME", previous.toRawUTF8(), 1);
        }
    }

    ConfigFolder(const ConfigFolder&) = delete;
    ConfigFolder& operator=(const ConfigFolder&) = delete;
    ConfigFolder(ConfigFolder&&) = delete;
    ConfigFolder& operator=(ConfigFolder&&) = delete;

private:
    juce::String previous = juce::SystemStats::getEnvironmentVariable("XDG_CONFIG_HOME", {});
};

} // namespace

TEST_CASE("Settings are kept in the hidden configuration folder", "[app][settings]") {
    const ConfigFolder unset{""};

    CHECK(settingsLocation() == juce::File{"~/.config/valtor/Valtor.settings"});
}

TEST_CASE("Settings are still there after reopening", "[app][settings]") {
    const juce::TemporaryFile folder;
    const ConfigFolder configured{folder.getFile().getFullPathName()};

    openSettings()->setValue("lastSound", "loud");

    CHECK(settingsLocation().isAChildOf(folder.getFile()));
    CHECK(openSettings()->getValue("lastSound") == "loud");
    folder.getFile().deleteRecursively();
}

#endif
