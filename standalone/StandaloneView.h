#pragma once

#include "standalone/audio/AudioSession.h"
#include "ui/theme/ValtorLookAndFeel.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace valtor::standalone {

/// The controls of something that works around the rig, such as a recorder.
struct ToolPanel {
    juce::String title;
    std::unique_ptr<juce::Component> content;
};

/// The shared editor below a bar for sound and audio settings. A second bar opens
/// one tool panel at a time.
class StandaloneView final : public juce::Component, private juce::ChangeListener {
public:
    static constexpr int toolPanelHeight = 150;

    StandaloneView(
        juce::AudioProcessor& processor,
        AudioSession& audioSession,
        std::vector<ToolPanel> toolPanels
    );
    ~StandaloneView() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    /// Passes keys on to the tools, open or not, and then to the editor, wherever
    /// in the window the focus is.
    bool keyPressed(const juce::KeyPress& key) override;

    /// Opens a tool panel and closes the others, or closes the one that is open.
    void toggleTool(std::size_t index);

private:
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void updateStatus();
    void showAudioSettings();

    [[nodiscard]] int toolsHeight() const;

    AudioSession& session;
    ui::ValtorLookAndFeel lookAndFeel;
    juce::ToggleButton soundButton;
    juce::TextButton settingsButton;
    juce::Label status;
    std::vector<ToolPanel> tools;
    std::vector<std::unique_ptr<juce::TextButton>> toolButtons;
    std::optional<std::size_t> openTool;
    std::unique_ptr<juce::AudioProcessorEditor> editor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StandaloneView)
};

} // namespace valtor::standalone
