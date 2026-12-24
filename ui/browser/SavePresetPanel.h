#pragma once

#include "model/library/PresetLibrary.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace valtor::ui {

/// Asks for a name, folder and tags, then saves the current rig as a preset.
class SavePresetPanel final : public juce::Component {
public:
    explicit SavePresetPanel(const model::PresetLibrary& presetLibrary);

    /// Clears the form, except for the folder, and puts the cursor in the name.
    void open();

    void setPresetName(const juce::String& name) { nameField.setText(name); }

    /// The same as pressing the button. Asks first if the preset exists already.
    void save();

    void resized() override;

    /// Provides the units to save.
    std::function<std::vector<model::UnitState>()> currentUnits;
    std::function<void()> onSaved;
    std::function<void()> onCancelled;

private:
    void addField(juce::Label& label, juce::TextEditor& field, const juce::String& title);
    [[nodiscard]] model::Preset enteredPreset() const;
    void setReplaceMode(bool shouldReplace);

    const model::PresetLibrary& library;
    bool willReplace = false;
    juce::Label nameLabel;
    juce::Label folderLabel;
    juce::Label tagsLabel;
    juce::TextEditor nameField;
    juce::TextEditor folderField;
    juce::TextEditor tagsField;
    juce::Label message;
    juce::TextButton saveButton;
    juce::TextButton cancelButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SavePresetPanel)
};

} // namespace valtor::ui
