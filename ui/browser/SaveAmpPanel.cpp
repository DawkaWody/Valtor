#include "ui/browser/SaveAmpPanel.h"

namespace valtor::ui {

namespace {

constexpr int rowHeight = 28;
constexpr int rowGap = 8;
constexpr int labelWidth = 140;
constexpr int buttonWidth = 130;

} // namespace

SaveAmpPanel::SaveAmpPanel(const model::AmpLibrary& ampLibrary)
    : library(ampLibrary) {
    nameLabel.setText(TRANS("Name of the amp"), juce::dontSendNotification);
    nameField.setTitle(nameLabel.getText());
    nameField.onReturnKey = [this] { save(); };
    // A changed name may belong to another amp, so ask again.
    nameField.onTextChange = [this] { setReplaceMode(false); };
    saveButton.onClick = [this] { save(); };
    cancelButton.setButtonText(TRANS("Cancel"));
    cancelButton.onClick = [this] {
        if (onCancelled) {
            onCancelled();
        }
    };
    for (juce::Component* child : std::initializer_list<juce::Component*>{
             &nameLabel, &nameField, &saveButton, &cancelButton, &message
         }) {
        addAndMakeVisible(child);
    }
    setReplaceMode(false);
}

void SaveAmpPanel::openForSaving(const model::SavedAmp& amp) {
    newAmp = amp;
    renamed.reset();
    open({});
}

void SaveAmpPanel::openForRenaming(const model::AmpEntry& entry) {
    renamed = entry;
    open(juce::String::fromUTF8(entry.amp.name.c_str()));
}

void SaveAmpPanel::open(const juce::String& name) {
    nameField.setText(name, juce::dontSendNotification);
    setReplaceMode(false);
    if (isShowing()) {
        nameField.grabKeyboardFocus();
        nameField.selectAll();
    }
}

void SaveAmpPanel::setReplaceMode(bool shouldReplace) {
    willReplace = shouldReplace;
    const auto normalText = renamed ? TRANS("Rename") : TRANS("Save amp");
    saveButton.setButtonText(shouldReplace ? TRANS("Replace it") : normalText);
    message.setText(
        shouldReplace ? TRANS("An amp with this name exists already.") : juce::String{},
        juce::dontSendNotification
    );
}

void SaveAmpPanel::save() {
    const auto name = nameField.getText().trim().toStdString();
    if (renamed) {
        showResult(library.rename(*renamed, name), name);
        return;
    }
    newAmp.name = name;
    showResult(library.save(newAmp, willReplace), name);
}

void SaveAmpPanel::showResult(model::SaveResult result, const std::string& name) {
    juce::String text;
    switch (result) {
    case model::SaveResult::saved:
        if (onSaved) {
            onSaved(name);
        }
        return;
    case model::SaveResult::alreadyExists:
        if (!renamed) {
            setReplaceMode(true);
            return;
        }
        text = TRANS("An amp with this name exists already.");
        break;
    case model::SaveResult::unusableName:
        text = TRANS("Please enter a name with letters or numbers.");
        break;
    case model::SaveResult::failed:
        text = TRANS("The amp couldn't be written. Is the disk full or read-only?");
        break;
    }
    message.setText(text, juce::dontSendNotification);
}

void SaveAmpPanel::resized() {
    auto area = getLocalBounds();
    auto nameRow = area.removeFromTop(rowHeight);
    nameLabel.setBounds(nameRow.removeFromLeft(labelWidth));
    nameField.setBounds(nameRow);
    area.removeFromTop(rowGap);
    auto buttons = area.removeFromTop(rowHeight);
    saveButton.setBounds(buttons.removeFromLeft(buttonWidth));
    buttons.removeFromLeft(rowGap);
    cancelButton.setBounds(buttons.removeFromLeft(buttonWidth));
    message.setBounds(area.removeFromTop(rowHeight));
}

} // namespace valtor::ui
