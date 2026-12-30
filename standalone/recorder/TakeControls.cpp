#include "standalone/recorder/TakeControls.h"

#include "model/library/TextFile.h"

#include <algorithm>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr int rowHeight = 26;
constexpr int gap = 4;
constexpr int ratingWidth = 96;
constexpr int deleteWidth = 70;
constexpr int loopWidth = 64;

juce::String textOf(const std::string& text) {
    return juce::String::fromUTF8(text.c_str());
}

} // namespace

TakeControls::TakeControls(TakeDesk& takeDesk)
    : desk(takeDesk) {
    name.setTitle(TRANS("Name of the take"));
    name.setSelectAllWhenFocused(true);
    name.onReturnKey = [this] { commitName(); };
    name.onFocusLost = [this] { commitName(); };
    addAndMakeVisible(name);

    rating.setTitle(TRANS("Rating"));
    rating.addItem(TRANS("No rating"), 1);
    for (int stars = 1; stars <= model::Take::maximumRating; ++stars) {
        rating.addItem(juce::String(stars) + " / 5", stars + 1);
    }
    rating.onChange = [this] {
        editTake([this](model::Take& changed) { changed.rating = rating.getSelectedId() - 1; });
    };
    addAndMakeVisible(rating);

    addButton(deleteButton, TRANS("Delete"), TRANS("Moves the take to the trash"));
    addButton(playButton, TRANS("Play"), TRANS("Plays the take as it was recorded"));
    addButton(
        throughRigButton,
        TRANS("Play through rig"),
        TRANS("Plays the dry guitar of the take through the rig as it is now")
    );
    addButton(loopButton, TRANS("Loop"), TRANS("Repeats the take until you stop it"));
    addButton(loadRigButton, TRANS("Load its rig"), TRANS("The rig that the take was played with"));
    addButton(exportButton, TRANS("Export..."), TRANS("Writes a WAV or FLAC file"));

    deleteButton.onClick = [this] { desk.removeTake(*take); };
    playButton.onClick = [this] { desk.togglePlaying(*take, TakePlayer::Mode::asRecorded); };
    throughRigButton.onClick = [this] { desk.togglePlaying(*take, TakePlayer::Mode::throughRig); };
    loopButton.onClick = [this] { desk.player().setLooping(loopButton.getToggleState()); };
    loadRigButton.onClick = [this] { desk.loadRig(*take); };
    exportButton.onClick = [this] {
        if (desk.exportProgress()) {
            desk.cancelExport();
        } else {
            showExportMenu();
        }
    };
    show(std::nullopt);
}

TakeControls::~TakeControls() {
    commitName();
}

void TakeControls::addButton(
    juce::Button& button, const juce::String& text, const juce::String& tooltip
) {
    button.setButtonText(text);
    button.setTooltip(tooltip);
    addAndMakeVisible(button);
}

void TakeControls::show(const std::optional<model::Take>& newTake) {
    const bool isSame = take && newTake && take->folder == newTake->folder;
    if (!isSame) {
        commitName();
    }
    // A name that is being typed stays.
    const bool isTyping = isSame && name.hasKeyboardFocus(true);
    take = newTake;
    if (!isTyping) {
        name.setText(take ? textOf(take->name) : juce::String{}, false);
    }
    rating.setSelectedId(take ? take->rating + 1 : 0, juce::dontSendNotification);
    updateButtons();
}

void TakeControls::updateButtons() {
    const bool isUsable = take.has_value() && !desk.isRecording();
    for (juce::Component* control :
         {static_cast<juce::Component*>(&name),
          static_cast<juce::Component*>(&rating),
          static_cast<juce::Component*>(&deleteButton),
          static_cast<juce::Component*>(&playButton),
          static_cast<juce::Component*>(&throughRigButton),
          static_cast<juce::Component*>(&loadRigButton)}) {
        control->setEnabled(isUsable);
    }
    const auto progress = desk.exportProgress();
    exportButton.setEnabled(isUsable || progress);
    exportButton.setButtonText(
        progress ? TRANS("Cancel export") + " (" +
                       juce::String(juce::roundToInt(100.0 * *progress)) + "%)"
                 : TRANS("Export...")
    );

    const bool isPlaying = take && desk.playingTake() == take->folder;
    const bool isRig = desk.playingMode() == TakePlayer::Mode::throughRig;
    playButton.setButtonText(isPlaying && !isRig ? TRANS("Stop") : TRANS("Play"));
    throughRigButton.setButtonText(isPlaying && isRig ? TRANS("Stop") : TRANS("Play through rig"));
}

void TakeControls::commitName() {
    const auto text = name.getText().trim();
    if (!take || textOf(take->name) == text) {
        return;
    }
    if (text.isEmpty()) {
        name.setText(textOf(take->name), false);
        return;
    }
    editTake([&text](model::Take& changed) { changed.name = text.toStdString(); });
}

void TakeControls::editTake(const std::function<void(model::Take&)>& change) {
    if (!take) {
        return;
    }
    const auto folder = take->folder;
    desk.edit([&](model::Session& session) {
        const auto entry = std::ranges::find(session.takes, folder, &model::Take::folder);
        if (entry != session.takes.end()) {
            change(*entry);
            take = *entry;
        }
    });
    if (onEdited) {
        onEdited();
    }
}

void TakeControls::showExportMenu() {
    juce::PopupMenu menu;
    menu.addItem(TRANS("As recorded, WAV"), [this] { chooseExportFile(false, ".wav"); });
    menu.addItem(TRANS("As recorded, FLAC"), [this] { chooseExportFile(false, ".flac"); });
    menu.addItem(TRANS("With the current rig, WAV"), [this] { chooseExportFile(true, ".wav"); });
    menu.addItem(TRANS("With the current rig, FLAC"), [this] { chooseExportFile(true, ".flac"); });
    menu.showMenuAsync(
        juce::PopupMenu::Options{}.withTargetComponent(exportButton).withDeletionCheck(*this)
    );
}

void TakeControls::chooseExportFile(bool withCurrentRig, const juce::String& extension) {
    if (!take) {
        return;
    }
    const auto suggestion = textOf(model::safeFileName(take->name)) + extension;
    chooser = std::make_unique<juce::FileChooser>(
        TRANS("Export the take"), desk.sessions().root().getChildFile(suggestion), "*" + extension
    );
    // JUCE defines these flags as signed numbers.
    // NOLINTNEXTLINE(bugprone-signed-bitwise)
    constexpr auto options = juce::FileBrowserComponent::saveMode |
                             juce::FileBrowserComponent::canSelectFiles |
                             juce::FileBrowserComponent::warnAboutOverwriting;
    chooser->launchAsync(
        options,
        [this, exported = *take, withCurrentRig, extension](const juce::FileChooser& done) {
            auto file = done.getResult();
            if (file == juce::File{}) {
                return;
            }
            if (!file.hasFileExtension(extension)) {
                // The user was only asked about replacing the name without the ending.
                file = file.getSiblingFile(file.getFileName() + extension).getNonexistentSibling();
            }
            desk.exportTake(exported, file, withCurrentRig);
        }
    );
}

void TakeControls::resized() {
    auto area = getLocalBounds();
    auto first = area.removeFromTop(rowHeight);
    deleteButton.setBounds(first.removeFromRight(deleteWidth));
    first.removeFromRight(gap);
    rating.setBounds(first.removeFromRight(ratingWidth));
    first.removeFromRight(gap);
    name.setBounds(first);

    area.removeFromTop(gap);
    auto second = area.removeFromTop(rowHeight);
    loopButton.setBounds(second.removeFromRight(loopWidth));
    second.removeFromRight(gap);
    const int half = (getWidth() - gap) / 2;
    playButton.setBounds(second.removeFromLeft(second.getWidth() / 3));
    second.removeFromLeft(gap);
    throughRigButton.setBounds(second);

    area.removeFromTop(gap);
    auto third = area.removeFromTop(rowHeight);
    loadRigButton.setBounds(third.removeFromLeft(half));
    third.removeFromLeft(gap);
    exportButton.setBounds(third);
}

} // namespace valtor::standalone
