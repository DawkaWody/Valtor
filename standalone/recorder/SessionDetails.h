#pragma once

#include "standalone/recorder/TakeDesk.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace valtor::standalone {

/// The name, tempo and notes of the open session, and the folder of all sessions.
class SessionDetails final : public juce::Component {
public:
    explicit SessionDetails(TakeDesk& takeDesk);
    ~SessionDetails() override;

    /// Shows the open session.
    void refresh();

    /// Saves what was typed. Call it before another session is opened.
    void commit();

    void setFolderButtonEnabled(bool shouldBeEnabled) { folderButton.setEnabled(shouldBeEnabled); }

    void resized() override;

    /// Called after the name of the session or the folder of all sessions has changed.
    std::function<void()> onChanged;

private:
    void chooseFolder();

    TakeDesk& desk;
    juce::Label nameLabel;
    juce::TextEditor name;
    juce::Label tempoLabel;
    juce::TextEditor tempo;
    juce::TextEditor notes;
    juce::TextButton folderButton;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SessionDetails)
};

} // namespace valtor::standalone
