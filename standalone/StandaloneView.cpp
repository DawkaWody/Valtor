#include "standalone/StandaloneView.h"

#include "ui/theme/Colours.h"

namespace valtor::standalone {

namespace {

constexpr int barHeight = 40;
constexpr int barPadding = 6;
constexpr int soundButtonWidth = 110;
constexpr int settingsButtonWidth = 130;
constexpr int defaultWidth = 860;
constexpr int defaultHeight = 440;

} // namespace

StandaloneView::StandaloneView(juce::AudioProcessor& processor, AudioSession& audioSession)
    : session(audioSession)
    , editor(processor.createEditorAndMakeActive()) {
    setLookAndFeel(&lookAndFeel);

    soundButton.setButtonText(TRANS("Sound on"));
    soundButton.onClick = [this] { session.setSoundOn(soundButton.getToggleState()); };
    settingsButton.setButtonText(TRANS("Audio settings"));
    settingsButton.onClick = [this] { showAudioSettings(); };
    status.setMinimumHorizontalScale(0.7F);

    addAndMakeVisible(soundButton);
    addAndMakeVisible(settingsButton);
    addAndMakeVisible(status);
    addAndMakeVisible(*editor);

    session.deviceManager().addChangeListener(this);
    updateStatus();
    setSize(defaultWidth, defaultHeight);
}

StandaloneView::~StandaloneView() {
    session.deviceManager().removeChangeListener(this);
    session.setSoundOn(false);
    editor->processor.editorBeingDeleted(editor.get());
    setLookAndFeel(nullptr);
}

void StandaloneView::paint(juce::Graphics& graphics) {
    graphics.fillAll(ui::colours::panel);
}

void StandaloneView::resized() {
    auto area = getLocalBounds();
    auto bar = area.removeFromTop(barHeight).reduced(barPadding);
    soundButton.setBounds(bar.removeFromLeft(soundButtonWidth));
    settingsButton.setBounds(bar.removeFromRight(settingsButtonWidth));
    status.setBounds(bar);
    editor->setBounds(area);
}

void StandaloneView::changeListenerCallback(juce::ChangeBroadcaster* /*source*/) {
    updateStatus();
}

void StandaloneView::updateStatus() {
    status.setText(session.statusText(), juce::dontSendNotification);
}

void StandaloneView::showAudioSettings() {
    constexpr int width = 520;
    constexpr int height = 420;
    auto selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
        session.deviceManager(), 1, 1, 1, 2, false, false, false, false
    );
    selector->setSize(width, height);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(selector.release());
    options.dialogTitle = TRANS("Audio settings");
    options.dialogBackgroundColour = ui::colours::background;
    options.componentToCentreAround = this;
    options.launchAsync();
}

} // namespace valtor::standalone
