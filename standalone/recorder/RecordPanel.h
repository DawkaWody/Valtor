#pragma once

#include "standalone/recorder/SessionDetails.h"
#include "standalone/recorder/TakeControls.h"
#include "standalone/recorder/TakeDesk.h"
#include "ui/components/LevelMeter.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::standalone {

/// The controls for recording, the takes of the open session and its details.
class RecordPanel final : public juce::Component, private juce::ListBoxModel, private juce::Timer {
public:
    /// The desk must outlive this object.
    explicit RecordPanel(TakeDesk& takeDesk);
    ~RecordPanel() override;

    /// Shows the details of the session in place of the selected take.
    void setDetailsOpen(bool shouldBeOpen);

    void selectTake(int row) { takeList.selectRow(row); }

    /// Shows the state of the desk. A timer does this regularly.
    void refresh();

    void resized() override;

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
    void openSession();
    void showSessions();
    void showTakes();
    void showNotice();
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
    TakeControls takeControls;
    SessionDetails details;
    juce::Label notice;
    juce::TextButton yesButton;
    juce::TextButton noButton;
    int refreshesUntilDiskCheck = 0;
    double secondsLeft = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RecordPanel)
};

} // namespace valtor::standalone
