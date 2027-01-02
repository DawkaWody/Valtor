#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::standalone {

enum class HelpSystem { pipeWire, windows };

/// How to send Valtor's sound to calls, streams and recorders.
[[nodiscard]] juce::String liveOutputHelp(HelpSystem system);

/// Shows the help for the system that Valtor runs on. The text can be copied,
/// because it contains commands and addresses.
class LiveOutputHelp final : public juce::Component {
public:
    explicit LiveOutputHelp(HelpSystem system);

    void resized() override;

    /// Opens the help in a window of its own.
    static void open(juce::Component& nextTo);

private:
    juce::TextEditor text;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LiveOutputHelp)
};

} // namespace valtor::standalone
