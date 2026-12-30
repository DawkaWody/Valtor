#include "standalone/recorder/SessionDetails.h"

#include <algorithm>

namespace valtor::standalone {

namespace {

constexpr int rowHeight = 26;
constexpr int gap = 4;
constexpr int nameLabelWidth = 48;
constexpr int tempoLabelWidth = 52;
constexpr int tempoWidth = 52;
constexpr int folderButtonWidth = 90;
constexpr int longestTempo = 6;

} // namespace

SessionDetails::SessionDetails(TakeDesk& takeDesk)
    : desk(takeDesk) {
    nameLabel.setText(TRANS("Name"), juce::dontSendNotification);
    name.setTitle(TRANS("Name of the session"));
    tempoLabel.setText(TRANS("Tempo"), juce::dontSendNotification);
    tempo.setTitle(TRANS("Tempo in beats per minute"));
    tempo.setInputRestrictions(longestTempo, "0123456789.");
    notes.setTitle(TRANS("Notes"));
    notes.setMultiLine(true);
    notes.setReturnKeyStartsNewLine(true);
    notes.setTextToShowWhenEmpty(TRANS("Notes"), findColour(juce::Label::textColourId));
    for (auto* field : {&name, &tempo, &notes}) {
        field->onFocusLost = [this] { commit(); };
        field->onReturnKey = [this] { commit(); };
        addAndMakeVisible(field);
    }
    folderButton.setButtonText(TRANS("Folder..."));
    folderButton.setTooltip(TRANS("Where all sessions are kept"));
    folderButton.onClick = [this] { chooseFolder(); };
    addAndMakeVisible(nameLabel);
    addAndMakeVisible(tempoLabel);
    addAndMakeVisible(folderButton);
    refresh();
}

SessionDetails::~SessionDetails() {
    onChanged = nullptr;
    commit();
}

void SessionDetails::refresh() {
    const auto& session = desk.sessions().session();
    name.setText(juce::String::fromUTF8(session.name.c_str()), false);
    tempo.setText(juce::String(session.tempo), false);
    notes.setText(juce::String::fromUTF8(session.notes.c_str()), false);
}

void SessionDetails::commit() {
    const auto newName = name.getText().trim();
    const double newTempo = tempo.getText().getDoubleValue();
    const auto oldName = desk.sessions().session().name;
    desk.edit([&](model::Session& session) {
        if (newName.isNotEmpty()) {
            session.name = newName.toStdString();
        }
        if (newTempo > 0.0) {
            session.tempo =
                std::clamp(newTempo, model::Session::minimumTempo, model::Session::maximumTempo);
        }
        session.notes = notes.getText().toStdString();
    });
    if (desk.sessions().session().name != oldName && onChanged) {
        onChanged();
    }
}

void SessionDetails::chooseFolder() {
    commit();
    chooser = std::make_unique<juce::FileChooser>(
        TRANS("Choose the folder for sessions"), desk.sessions().root()
    );
    constexpr auto options =
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories;
    chooser->launchAsync(options, [this](const juce::FileChooser& done) {
        const auto folder = done.getResult();
        if (folder == juce::File{} || desk.isRecording()) {
            return;
        }
        desk.player().stop();
        desk.sessions().setRoot(folder);
        refresh();
        if (onChanged) {
            onChanged();
        }
    });
}

void SessionDetails::resized() {
    auto area = getLocalBounds();
    auto row = area.removeFromTop(rowHeight);
    folderButton.setBounds(row.removeFromRight(folderButtonWidth));
    row.removeFromRight(gap);
    tempo.setBounds(row.removeFromRight(tempoWidth));
    tempoLabel.setBounds(row.removeFromRight(tempoLabelWidth));
    nameLabel.setBounds(row.removeFromLeft(nameLabelWidth));
    name.setBounds(row);
    area.removeFromTop(gap);
    notes.setBounds(area);
}

} // namespace valtor::standalone
