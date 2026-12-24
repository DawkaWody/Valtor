#include "ui/browser/SavePresetPanel.h"

namespace valtor::ui {

namespace {

constexpr int rowHeight = 28;
constexpr int rowGap = 8;
constexpr int labelWidth = 140;
constexpr int buttonWidth = 130;

std::string trimmedText(const juce::TextEditor& field) {
    return field.getText().trim().toStdString();
}

} // namespace

SavePresetPanel::SavePresetPanel(const model::PresetLibrary& presetLibrary)
    : library(presetLibrary) {
    addField(nameLabel, nameField, TRANS("Name"));
    addField(folderLabel, folderField, TRANS("Folder (optional)"));
    addField(tagsLabel, tagsField, TRANS("Tags, with commas"));
    saveButton.onClick = [this] { save(); };
    cancelButton.setButtonText(TRANS("Cancel"));
    cancelButton.onClick = [this] {
        if (onCancelled) {
            onCancelled();
        }
    };
    addAndMakeVisible(saveButton);
    addAndMakeVisible(cancelButton);
    addAndMakeVisible(message);
    setReplaceMode(false);
}

void SavePresetPanel::addField(
    juce::Label& label, juce::TextEditor& field, const juce::String& title
) {
    label.setText(title, juce::dontSendNotification);
    field.setTitle(title);
    field.onReturnKey = [this] { save(); };
    // A changed name may belong to another preset, so ask again.
    field.onTextChange = [this] { setReplaceMode(false); };
    addAndMakeVisible(label);
    addAndMakeVisible(field);
}

void SavePresetPanel::open() {
    nameField.clear();
    tagsField.clear();
    setReplaceMode(false);
    if (isShowing()) {
        nameField.grabKeyboardFocus();
    }
}

void SavePresetPanel::setReplaceMode(bool shouldReplace) {
    willReplace = shouldReplace;
    saveButton.setButtonText(shouldReplace ? TRANS("Replace it") : TRANS("Save preset"));
    message.setText(
        shouldReplace ? TRANS("A preset with this name exists already.") : juce::String{},
        juce::dontSendNotification
    );
}

model::Preset SavePresetPanel::enteredPreset() const {
    juce::StringArray tags;
    tags.addTokens(tagsField.getText().toLowerCase(), ",", {});
    tags.trim();
    tags.removeEmptyStrings();
    tags.removeDuplicates(false);

    model::Preset preset{.name = trimmedText(nameField), .tags = {}, .units = {}};
    for (const auto& tag : tags) {
        preset.tags.push_back(tag.toStdString());
    }
    if (currentUnits) {
        preset.units = currentUnits();
    }
    return preset;
}

void SavePresetPanel::save() {
    switch (library.save(enteredPreset(), trimmedText(folderField), willReplace)) {
    case model::SaveResult::saved:
        if (onSaved) {
            onSaved();
        }
        break;
    case model::SaveResult::alreadyExists:
        setReplaceMode(true);
        break;
    case model::SaveResult::unusableName:
        message.setText(
            TRANS("Please enter a name with letters or numbers."), juce::dontSendNotification
        );
        break;
    case model::SaveResult::failed:
        message.setText(
            TRANS("The preset couldn't be written. Is the disk full or read-only?"),
            juce::dontSendNotification
        );
        break;
    }
}

void SavePresetPanel::resized() {
    auto area = getLocalBounds();
    const auto placeRow = [&area](juce::Component& label, juce::Component& field) {
        auto row = area.removeFromTop(rowHeight);
        label.setBounds(row.removeFromLeft(labelWidth));
        field.setBounds(row);
        area.removeFromTop(rowGap);
    };
    placeRow(nameLabel, nameField);
    placeRow(folderLabel, folderField);
    placeRow(tagsLabel, tagsField);
    auto buttons = area.removeFromTop(rowHeight);
    saveButton.setBounds(buttons.removeFromLeft(buttonWidth));
    buttons.removeFromLeft(rowGap);
    cancelButton.setBounds(buttons.removeFromLeft(buttonWidth));
    message.setBounds(area.removeFromTop(rowHeight));
}

} // namespace valtor::ui
