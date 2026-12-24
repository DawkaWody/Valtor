#pragma once

#include "standalone/audio/AudioSession.h"
#include "ui/theme/ValtorLookAndFeel.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace valtor::standalone {

/// The shared editor with a bar for sound and audio settings above it.
class StandaloneView final : public juce::Component, private juce::ChangeListener {
public:
    StandaloneView(juce::AudioProcessor& processor, AudioSession& audioSession);
    ~StandaloneView() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    /// Passes keys on to the editor, wherever in the window the focus is.
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void updateStatus();
    void showAudioSettings();

    AudioSession& session;
    ui::ValtorLookAndFeel lookAndFeel;
    juce::ToggleButton soundButton;
    juce::TextButton settingsButton;
    juce::Label status;
    std::unique_ptr<juce::AudioProcessorEditor> editor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StandaloneView)
};

} // namespace valtor::standalone
