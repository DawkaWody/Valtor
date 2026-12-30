#pragma once

#include "standalone/practice/StartCue.h"

#include <juce_data_structures/juce_data_structures.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::standalone {

/// Lets the user choose how a recording starts, and remembers it in the settings.
class StartChoice final : public juce::ComboBox {
public:
    /// The key names the setting. Cue and settings must outlive this object.
    StartChoice(StartCue& startCue, juce::PropertiesFile& settingsFile, const char* settingKey);

    [[nodiscard]] bool isOnFirstNote() const;

private:
    void apply();

    StartCue& cue;
    juce::PropertiesFile& settings;
    const char* key;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StartChoice)
};

} // namespace valtor::standalone
