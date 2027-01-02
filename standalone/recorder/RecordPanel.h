#pragma once

#include "standalone/practice/LetterKeys.h"
#include "standalone/practice/StartChoice.h"
#include "standalone/recorder/SessionDetails.h"
#include "standalone/recorder/TakeControls.h"
#include "standalone/recorder/TakeDesk.h"
#include "ui/components/LevelMeter.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::standalone {

/// The controls for recording, the takes of the open session and its details.
class RecordPanel final : public juce::Component, private juce::ListBoxModel, private juce::Timer {
public:
    /// Both must outlive this object. The settings remember how recordings start.
    RecordPanel(TakeDesk& takeDesk, juce::PropertiesFile& settings);
    ~RecordPanel() override;

    /// Shows the details of the session in place of the selected take.
    void setDetailsOpen(bool shouldBeOpen);

    void selectTake(int row) { takeList.selectRow(row); }

    /// Shows the state of the desk. A timer does this regularly.
    void refresh();

    void resized() override;

    /// R works wherever in the window the focus is, except while typing.
    bool keyPressed(const juce::KeyPress& key) override;

private:
    int getNumRows() override;
    void paintListBoxItem(
        int row, juce::Graphics& graphics, int width, int height, bool isSelected
    ) override;
    juce::String getNameForRow(int row) override;
    void selectedRowsChanged(int lastRowSelected) override;
    void deleteKeyPressed(int lastRowSelected) override;
    void returnKeyPressed(int lastRowSelected) override;

    void timerCallback() override { refresh(); }

    void addTopRow();
    void addNoticeRow();
    void toggleRecording();
    void openSession();
    void showSessions();
    void showTakes();
    void showNotice();
    void showWaiting();
    void showClock();
    [[nodiscard]] std::optional<model::Take> takeAt(int row) const;

    TakeDesk& desk;
    juce::TextButton recordButton;
    ui::LevelMeter level;
    juce::Label clock;
    juce::ComboBox sessionList;
    juce::TextButton newButton;
    juce::TextButton detailsButton;
    juce::ListBox takeList;
    juce::Label startLabel;
    StartChoice start;
    TakeControls takeControls;
    SessionDetails details;
    juce::Label notice;
    juce::TextButton yesButton;
    juce::TextButton noButton;
    LetterKeys keys;
    bool wasWaiting = false;
    int refreshesUntilDiskCheck = 0;
    double secondsLeft = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RecordPanel)
};

} // namespace valtor::standalone
