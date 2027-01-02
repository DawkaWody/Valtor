#pragma once

#include "model/library/AmpLibrary.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>

namespace valtor::ui {

/// Asks for a name and saves an amp under it, or renames a saved one.
class SaveAmpPanel final : public juce::Component {
public:
    explicit SaveAmpPanel(const model::AmpLibrary& ampLibrary);

    void openForSaving(const model::SavedAmp& amp);
    void openForRenaming(const model::AmpEntry& entry);

    void setAmpName(const juce::String& name) { nameField.setText(name); }

    /// The same as pressing the button. Asks first if another amp would be replaced.
    void save();

    void resized() override;

    /// Called with the new name.
    std::function<void(const std::string& name)> onSaved;
    std::function<void()> onCancelled;

private:
    void open(const juce::String& name);
    void setReplaceMode(bool shouldReplace);
    void showResult(model::SaveResult result, const std::string& name);

    const model::AmpLibrary& library;
    model::SavedAmp newAmp;
    /// Only while renaming.
    std::optional<model::AmpEntry> renamed;
    bool willReplace = false;
    juce::Label nameLabel;
    juce::TextEditor nameField;
    juce::Label message;
    juce::TextButton saveButton;
    juce::TextButton cancelButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SaveAmpPanel)
};

} // namespace valtor::ui
