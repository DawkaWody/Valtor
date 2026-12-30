#pragma once

#include "standalone/practice/BackingTrackPlayer.h"
#include "standalone/practice/TrackPositionBar.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace valtor::standalone {

/// The controls of the backing track player.
class BackingTrackPanel final : public juce::Component, private juce::Timer {
public:
    /// The player must outlive this object.
    explicit BackingTrackPanel(BackingTrackPlayer& backingTrackPlayer);

    /// Shows what the player is doing now. Happens by itself several times a second.
    void update();

    void resized() override;

private:
    void timerCallback() override { update(); }

    void chooseFile();
    void setUpButtons();
    void setUpSliders();
    void setUpTuning();
    void applyTuning();
    void updateTuning(TrackTuning tuning);
    void updateLoop(const BackingTrackState& state, double lengthSeconds);
    [[nodiscard]] juce::String messageFor(const BackingTrackPlayer::Status& status);

    BackingTrackPlayer& player;
    juce::TextButton openButton;
    juce::Label message;
    juce::Label volumeLabel;
    juce::Slider volume;
    juce::TextButton playButton;
    TrackPositionBar position;
    juce::Label time;
    juce::ToggleButton loopButton;
    juce::TextButton startButton;
    juce::Slider loopStart;
    juce::TextButton endButton;
    juce::Slider loopEnd;
    juce::Label speedLabel;
    juce::Slider speed;
    juce::Label pitchLabel;
    juce::Slider pitch;
    juce::TextButton normalButton;
    std::unique_ptr<juce::FileChooser> fileChooser;

    /// Tells whether the audio device is asking for sound.
    unsigned lastBlockCount = 0;
    int updatesWithoutSound = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BackingTrackPanel)
};

} // namespace valtor::standalone
