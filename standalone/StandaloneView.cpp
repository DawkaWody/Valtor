#include "standalone/StandaloneView.h"

#include "ui/theme/Colours.h"

#include <algorithm>

namespace valtor::standalone {

namespace {

constexpr int barHeight = 40;
constexpr int barPadding = 6;
constexpr int toolBarHeight = 28;
constexpr int toolButtonWidth = 130;
constexpr int soundButtonWidth = 110;
constexpr int settingsButtonWidth = 130;
constexpr int defaultWidth = 920;
constexpr int defaultHeight = 700;

} // namespace

StandaloneView::StandaloneView(
    juce::AudioProcessor& processor, AudioSession& audioSession, std::vector<ToolPanel> toolPanels
)
    : session(audioSession)
    , tools(std::move(toolPanels))
    , editor(processor.createEditorAndMakeActive()) {
    setLookAndFeel(&lookAndFeel);

    soundButton.setButtonText(TRANS("Sound on"));
    soundButton.onClick = [this] {
        session.playback().setSoundOn(soundButton.getToggleState());
        updateStatus();
    };
    settingsButton.setButtonText(TRANS("Audio settings"));
    settingsButton.onClick = [this] { showAudioSettings(); };
    status.setMinimumHorizontalScale(0.7F);

    addAndMakeVisible(soundButton);
    addAndMakeVisible(settingsButton);
    addAndMakeVisible(status);
    addAndMakeVisible(*editor);
    for (std::size_t i = 0; i < tools.size(); ++i) {
        auto& button =
            *toolButtons.emplace_back(std::make_unique<juce::TextButton>(tools[i].title));
        button.onClick = [this, i] { toggleTool(i); };
        addAndMakeVisible(button);
        addChildComponent(*tools[i].content);
    }

    session.deviceManager().addChangeListener(this);
    session.playback().onDevicesChecked = [this] { updateStatus(); };
    updateStatus();
    setSize(defaultWidth, defaultHeight + toolsHeight());
}

StandaloneView::~StandaloneView() {
    session.deviceManager().removeChangeListener(this);
    session.playback().onDevicesChecked = nullptr;
    session.playback().setSoundOn(false);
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
    if (!tools.empty()) {
        auto toolBar = area.removeFromTop(toolBarHeight).reduced(barPadding, 0);
        for (auto& button : toolButtons) {
            button->setBounds(toolBar.removeFromLeft(toolButtonWidth).withTrimmedRight(barPadding));
        }
    }
    if (openTool) {
        tools[*openTool].content->setBounds(
            area.removeFromTop(toolPanelHeight).reduced(barPadding, 0)
        );
    }
    editor->setBounds(area);
}

bool StandaloneView::keyPressed(const juce::KeyPress& key) {
    const bool isToolKey = std::ranges::any_of(tools, [&key](const ToolPanel& tool) {
        return tool.content->keyPressed(key);
    });
    return isToolKey || editor->keyPressed(key);
}

void StandaloneView::toggleTool(std::size_t index) {
    const int previousHeight = toolsHeight();
    openTool = openTool == index ? std::nullopt : std::optional{index};
    for (std::size_t i = 0; i < tools.size(); ++i) {
        const bool isOpen = openTool == i;
        tools[i].content->setVisible(isOpen);
        toolButtons[i]->setToggleState(isOpen, juce::dontSendNotification);
    }
    // The window grows with the panel, so the rig keeps its size.
    setSize(getWidth(), getHeight() + toolsHeight() - previousHeight);
    resized();
}

int StandaloneView::toolsHeight() const {
    return (tools.empty() ? 0 : toolBarHeight) + (openTool ? toolPanelHeight : 0);
}

void StandaloneView::changeListenerCallback(juce::ChangeBroadcaster* /*source*/) {
    updateStatus();
}

void StandaloneView::updateStatus() {
    soundButton.setToggleState(session.playback().isSoundOn(), juce::dontSendNotification);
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
