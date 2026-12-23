#include "standalone/MainWindow.h"

#include "ui/theme/Colours.h"

namespace valtor::standalone {

namespace {

constexpr int minimumWidth = 640;
constexpr int minimumHeight = 540;
constexpr int maximumWidth = 3840;
constexpr int maximumHeight = 2160;

} // namespace

MainWindow::MainWindow(const juce::String& title, std::unique_ptr<juce::Component> content)
    : DocumentWindow(title, ui::colours::background, allButtons) {
    setUsingNativeTitleBar(true);
    setContentOwned(content.release(), true);
    setResizable(true, false);
    setResizeLimits(minimumWidth, minimumHeight, maximumWidth, maximumHeight);
    centreWithSize(getWidth(), getHeight());
    setVisible(true);
}

void MainWindow::closeButtonPressed() {
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}

} // namespace valtor::standalone
