#pragma once

#include "standalone/recorder/TakeDesk.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>

namespace valtor::standalone {

/// Everything that can be done with the selected take.
class TakeControls final : public juce::Component {
public:
    explicit TakeControls(TakeDesk& takeDesk);
    ~TakeControls() override;

    /// Shows a take, or nothing if none is selected.
    void show(const std::optional<model::Take>& newTake);

    /// Shows what plays and which buttons can be used now.
    void updateButtons();

    /// Asks for a file and writes the take to it.
    void chooseExportFile(bool withCurrentRig, const juce::String& extension);

    void resized() override;

    /// Called after a take was renamed or rated.
    std::function<void()> onEdited;

private:
    void showExportMenu();
    void commitName();
    void editTake(const std::function<void(model::Take&)>& change);
    void addButton(juce::Button& button, const juce::String& text, const juce::String& tooltip);

    TakeDesk& desk;
    std::optional<model::Take> take;
    juce::TextEditor name;
    juce::ComboBox rating;
    juce::TextButton deleteButton;
    juce::TextButton playButton;
    juce::TextButton throughRigButton;
    juce::ToggleButton loopButton;
    juce::TextButton loadRigButton;
    juce::TextButton exportButton;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TakeControls)
};

} // namespace valtor::standalone
