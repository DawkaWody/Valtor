#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace valtor::standalone {

class MainWindow final : public juce::DocumentWindow {
public:
    MainWindow(const juce::String& title, std::unique_ptr<juce::Component> content);

    void closeButtonPressed() override;

    /// Keys work at once, before anything inside the window was clicked.
    bool keyPressed(const juce::KeyPress& key) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
};

} // namespace valtor::standalone
