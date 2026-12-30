#include "standalone/AudioSettingsView.h"

#include "standalone/LiveOutputHelp.h"

namespace valtor::standalone {

namespace {

constexpr int width = 520;
constexpr int height = 460;
constexpr int buttonHeight = 28;
constexpr int buttonWidth = 260;
constexpr int padding = 6;

} // namespace

AudioSettingsView::AudioSettingsView(juce::AudioDeviceManager& devices)
    : selector(devices, 1, 1, 1, 2, false, false, false, false) {
    helpButton.setButtonText(TRANS("Use Valtor in other programs..."));
    helpButton.onClick = [this] { LiveOutputHelp::open(*this); };
    addAndMakeVisible(selector);
    addAndMakeVisible(helpButton);
    setSize(width, height);
}

void AudioSettingsView::resized() {
    auto area = getLocalBounds();
    helpButton.setBounds(area.removeFromBottom(buttonHeight + 2 * padding)
                             .reduced(padding)
                             .withSizeKeepingCentre(buttonWidth, buttonHeight));
    selector.setBounds(area);
}

} // namespace valtor::standalone
