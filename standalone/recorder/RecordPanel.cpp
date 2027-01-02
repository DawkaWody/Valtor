#include "standalone/recorder/RecordPanel.h"

#include "ui/theme/Colours.h"

#include <algorithm>
#include <utility>

namespace valtor::standalone {

namespace {

constexpr auto startKey = "recorderStart";

constexpr int refreshesPerSecond = 20;
constexpr int secondsBetweenDiskChecks = 2;
constexpr double lowDiskSeconds = 600.0;

constexpr int topRowHeight = 28;
constexpr int noticeHeight = 24;
constexpr int listRowHeight = 20;
constexpr int gap = 4;
constexpr int startHeight = 24;
constexpr int startLabelWidth = 44;
constexpr int recordWidth = 90;
constexpr int levelWidth = 56;
constexpr int levelInset = 9;
constexpr int clockWidth = 160;
constexpr int newWidth = 50;
constexpr int detailsWidth = 80;
constexpr int answerWidth = 150;
constexpr int shortAnswerWidth = 80;

juce::String clockText(double seconds) {
    const int total = static_cast<int>(seconds);
    return juce::String(total / 60) + ":" + juce::String(total % 60).paddedLeft('0', 2);
}

juce::String timeLeftText(double seconds) {
    const int minutes = static_cast<int>(seconds / 60.0);
    return minutes < 120 ? juce::String(minutes) + " min" : juce::String(minutes / 60) + " h";
}

} // namespace

RecordPanel::RecordPanel(TakeDesk& takeDesk, juce::PropertiesFile& settings)
    : desk(takeDesk)
    , start(takeDesk.recorder().startCue(), settings, startKey)
    , takeControls(takeDesk)
    , details(takeDesk) {
    addTopRow();
    takeList.setModel(this);
    takeList.setRowHeight(listRowHeight);
    takeList.setTitle(TRANS("Takes"));
    takeList.setColour(juce::ListBox::backgroundColourId, ui::colours::background);
    addAndMakeVisible(takeList);
    startLabel.setText(TRANS("Start"), juce::dontSendNotification);
    addAndMakeVisible(startLabel);
    start.setTitle(TRANS("Start of the recording"));
    addAndMakeVisible(start);
    takeControls.onEdited = [this] { showTakes(); };
    addAndMakeVisible(takeControls);
    details.onChanged = [this] {
        showSessions();
        showTakes();
    };
    addChildComponent(details);
    addNoticeRow();

    showSessions();
    showTakes();
    takeList.selectRow(getNumRows() - 1);
    showNotice();
    refresh();
    startTimerHz(refreshesPerSecond);
}

RecordPanel::~RecordPanel() {
    takeControls.onEdited = nullptr;
    takeList.setModel(nullptr);
}

void RecordPanel::addTopRow() {
    recordButton.setColour(juce::TextButton::buttonOnColourId, ui::colours::warning);
    recordButton.setTriggeredOnMouseDown(true); // The moment of the press counts.
    recordButton.setTooltip(TRANS("Starts and ends a take, or cancels the count-in. Key: R"));
    recordButton.onClick = [this] { toggleRecording(); };
    level.setTitle(TRANS("Level of the guitar"));
    clock.setMinimumHorizontalScale(0.7F);
    sessionList.setTitle(TRANS("Session"));
    sessionList.onChange = [this] { openSession(); };
    newButton.setButtonText(TRANS("New"));
    newButton.setTooltip(TRANS("Starts a new session"));
    newButton.onClick = [this] {
        details.commit();
        desk.player().stop();
        desk.sessions().startNew();
        details.refresh();
        showSessions();
        showTakes();
        setDetailsOpen(true);
    };
    detailsButton.setButtonText(TRANS("Details"));
    detailsButton.setTooltip(TRANS("Name and notes of the session"));
    detailsButton.setClickingTogglesState(true);
    detailsButton.onClick = [this] { setDetailsOpen(detailsButton.getToggleState()); };
    for (juce::Component* child :
         {static_cast<juce::Component*>(&recordButton),
          static_cast<juce::Component*>(&level),
          static_cast<juce::Component*>(&clock),
          static_cast<juce::Component*>(&sessionList),
          static_cast<juce::Component*>(&newButton),
          static_cast<juce::Component*>(&detailsButton)}) {
        addAndMakeVisible(child);
    }
}

void RecordPanel::addNoticeRow() {
    notice.setMinimumHorizontalScale(0.7F);
    addAndMakeVisible(notice);
    yesButton.onClick = [this] {
        desk.answer(true);
        refresh();
    };
    noButton.onClick = [this] {
        desk.answer(false);
        refresh();
    };
    addChildComponent(yesButton);
    addChildComponent(noButton);
}

void RecordPanel::toggleRecording() {
    details.commit();
    desk.toggleRecording();
    refresh();
}

bool RecordPanel::keyPressed(const juce::KeyPress& key) {
    return keys.handle(key, [this](juce::juce_wchar letter) {
        if (letter == 'r') {
            toggleRecording();
        }
        return letter == 'r';
    });
}

void RecordPanel::openSession() {
    const int index = sessionList.getSelectedItemIndex();
    if (index == desk.sessions().openIndex() || desk.isRecording()) {
        return;
    }
    details.commit();
    takeControls.show(std::nullopt);
    desk.player().stop();
    desk.sessions().open(index);
    details.refresh();
    showSessions();
    showTakes();
    takeList.selectRow(getNumRows() - 1);
}

void RecordPanel::setDetailsOpen(bool shouldBeOpen) {
    detailsButton.setToggleState(shouldBeOpen, juce::dontSendNotification);
    details.setVisible(shouldBeOpen);
    takeControls.setVisible(!shouldBeOpen);
}

void RecordPanel::showSessions() {
    const auto& shelf = desk.sessions();
    sessionList.clear(juce::dontSendNotification);
    sessionList.addItemList(shelf.sessionNames(), 1);
    // A new session isn't in the list yet.
    sessionList.setTextWhenNothingSelected(juce::String::fromUTF8(shelf.session().name.c_str()));
    sessionList.setSelectedItemIndex(shelf.openIndex(), juce::dontSendNotification);
}

void RecordPanel::showTakes() {
    takeList.updateContent();
    takeList.repaint();
    takeControls.show(takeAt(takeList.getSelectedRow()));
}

void RecordPanel::refresh() {
    keys.update();
    const int numTakes = getNumRows();
    const bool hasNews = desk.update();
    const bool isWaiting = desk.recorder().isWaiting();
    if (hasNews) {
        showSessions();
        if (!details.hasKeyboardFocus(true)) { // Keeps what is being typed.
            details.refresh();
        }
        showTakes();
        if (getNumRows() > numTakes) {
            takeList.selectRow(getNumRows() - 1);
        }
    }
    if (isWaiting) {
        showWaiting();
    } else if (hasNews || wasWaiting) {
        showNotice();
    }
    wasWaiting = isWaiting;
    const bool isRecording = desk.isRecording();
    recordButton.setToggleState(isRecording, juce::dontSendNotification);
    recordButton.setButtonText(
        isWaiting     ? TRANS("Cancel (R)")
        : isRecording ? TRANS("Stop (R)")
                      : TRANS("Record (R)")
    );
    sessionList.setEnabled(!isRecording);
    newButton.setEnabled(!isRecording);
    details.setFolderButtonEnabled(!isRecording);
    level.update(desk.recorder().inputMeter().takePeak());
    takeControls.updateButtons();
    showClock();
}

void RecordPanel::showClock() {
    if (--refreshesUntilDiskCheck < 0) {
        refreshesUntilDiskCheck = secondsBetweenDiskChecks * refreshesPerSecond;
        secondsLeft = desk.secondsLeftOnDisk();
    }
    const double position =
        desk.isRecording() ? desk.recorder().seconds() : desk.player().positionSeconds();
    const bool isLow = secondsLeft < lowDiskSeconds;
    clock.setText(
        clockText(position) + "  |  " +
            (isLow ? TRANS("Disk almost full:") + " " : juce::String{}) +
            timeLeftText(secondsLeft) + " " + TRANS("free"),
        juce::dontSendNotification
    );
    clock.setColour(
        juce::Label::textColourId, isLow ? ui::colours::warning : ui::colours::quietText
    );
}

void RecordPanel::showWaiting() {
    const int beatsLeft = desk.recorder().startCue().beatsLeft();
    const auto text = beatsLeft > 0 ? TRANS("Recording starts in") + " " + juce::String{beatsLeft}
                      : start.isOnFirstNote() ? TRANS("Play to start the recording")
                                              : juce::String{};
    notice.setText(text, juce::dontSendNotification);
    notice.setTooltip({});
    notice.setColour(juce::Label::textColourId, ui::colours::accent);
    yesButton.setVisible(false);
    noButton.setVisible(false);
    resized();
}

void RecordPanel::showNotice() {
    const auto shown = desk.notice();
    notice.setText(shown.text, juce::dontSendNotification);
    notice.setTooltip(shown.text);
    notice.setColour(
        juce::Label::textColourId, shown.isWarning ? ui::colours::warning : ui::colours::text
    );
    using Question = TakeDesk::Question;
    const bool isAboutRig = shown.question == Question::bringBackRig;
    yesButton.setVisible(shown.question != Question::none);
    noButton.setVisible(shown.question != Question::none && !isAboutRig);
    if (isAboutRig) {
        yesButton.setButtonText(TRANS("Bring back my rig"));
    } else if (shown.question == Question::keepUnfinishedTake) {
        yesButton.setButtonText(TRANS("Keep"));
        noButton.setButtonText(TRANS("Delete"));
    } else {
        yesButton.setButtonText(TRANS("Delete"));
        noButton.setButtonText(TRANS("Cancel"));
    }
    resized();
}

std::optional<model::Take> RecordPanel::takeAt(int row) const {
    const auto& takes = desk.sessions().session().takes;
    const bool isThere = row >= 0 && std::cmp_less(row, takes.size());
    return isThere ? std::optional{takes[static_cast<std::size_t>(row)]} : std::nullopt;
}

int RecordPanel::getNumRows() {
    return static_cast<int>(desk.sessions().session().takes.size());
}

juce::String RecordPanel::getNameForRow(int row) {
    const auto take = takeAt(row);
    if (!take) {
        return {};
    }
    const auto rating =
        take->rating > 0 ? "  (" + juce::String(take->rating) + " / 5)" : juce::String{};
    return juce::String::fromUTF8(take->name.c_str()) + rating;
}

void RecordPanel::paintListBoxItem(
    int row, juce::Graphics& graphics, int width, int height, bool isSelected
) {
    const auto take = takeAt(row);
    if (!take) {
        return;
    }
    if (isSelected) {
        graphics.fillAll(ui::colours::outline);
    }
    constexpr int lengthWidth = 50;
    auto area = juce::Rectangle{width, height}.reduced(gap, 0);
    graphics.setFont(juce::FontOptions{14.0F});
    graphics.setColour(ui::colours::quietText);
    graphics.drawText(
        clockText(take->lengthSeconds),
        area.removeFromRight(lengthWidth),
        juce::Justification::centredRight
    );
    graphics.setColour(ui::colours::text);
    graphics.drawText(getNameForRow(row), area, juce::Justification::centredLeft);
}

void RecordPanel::selectedRowsChanged(int lastRowSelected) {
    takeControls.show(takeAt(lastRowSelected));
}

void RecordPanel::deleteKeyPressed(int lastRowSelected) {
    if (const auto take = takeAt(lastRowSelected)) {
        desk.removeTake(*take);
    }
}

void RecordPanel::returnKeyPressed(int lastRowSelected) {
    if (const auto take = takeAt(lastRowSelected)) {
        desk.togglePlaying(*take, TakePlayer::Mode::asRecorded);
    }
}

void RecordPanel::resized() {
    auto area = getLocalBounds().withTrimmedTop(gap);
    auto top = area.removeFromTop(topRowHeight);
    recordButton.setBounds(top.removeFromLeft(recordWidth));
    top.removeFromLeft(gap);
    level.setBounds(top.removeFromLeft(levelWidth).reduced(0, levelInset));
    clock.setBounds(top.removeFromLeft(clockWidth));
    detailsButton.setBounds(top.removeFromRight(detailsWidth));
    top.removeFromRight(gap);
    newButton.setBounds(top.removeFromRight(newWidth));
    top.removeFromRight(gap);
    sessionList.setBounds(top);

    auto bottom = area.removeFromBottom(noticeHeight);
    if (yesButton.isVisible()) {
        const bool isAlone = !noButton.isVisible();
        yesButton.setBounds(bottom.removeFromLeft(isAlone ? answerWidth : shortAnswerWidth));
        bottom.removeFromLeft(gap);
    }
    if (noButton.isVisible()) {
        noButton.setBounds(bottom.removeFromLeft(shortAnswerWidth));
    }
    notice.setBounds(bottom);

    area = area.reduced(0, gap);
    auto left = area.removeFromLeft((area.getWidth() * 2) / 5);
    auto startRow = left.removeFromBottom(startHeight);
    startLabel.setBounds(startRow.removeFromLeft(startLabelWidth));
    start.setBounds(startRow);
    left.removeFromBottom(gap / 2);
    takeList.setBounds(left);
    area.removeFromLeft(gap);
    takeControls.setBounds(area);
    details.setBounds(area);
}

} // namespace valtor::standalone
