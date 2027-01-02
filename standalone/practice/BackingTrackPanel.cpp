#include "standalone/practice/BackingTrackPanel.h"

#include <algorithm>
#include <array>

namespace valtor::standalone {

namespace {

constexpr int updatesPerSecond = 20;
/// Large buffers come less often than the updates.
constexpr int updatesUntilWarning = updatesPerSecond / 2;

constexpr int padding = 6;
constexpr int rowHeight = 30;
constexpr int rowGap = 6;
constexpr int buttonWidth = 90;
constexpr int timeWidth = 100;
constexpr int volumeWidth = 190;
constexpr int volumeLabelWidth = 60;
constexpr int volumeTextWidth = 60;
constexpr int loopTimeWidth = 130;
constexpr int loopTextWidth = 70;
constexpr int tuningLabelWidth = 50;
constexpr int speedWidth = 185;
constexpr int speedTextWidth = 60;
constexpr int pitchWidth = 225;
constexpr int pitchTextWidth = 100;

constexpr double loopStepSeconds = 0.05;

juce::String problemText(TrackProblem problem) {
    using enum TrackProblem;
    switch (problem) {
    case none:
        return {};
    case missing:
        return TRANS("The file doesn't exist any more:");
    case unreadable:
        return TRANS("Can't be played. It may be damaged, or not WAV, FLAC, OGG or MP3:");
    case tooLong:
        return TRANS("The file is too long (46 minutes at 48 kHz fit):");
    case outOfMemory:
        return TRANS("Not enough memory for all of this file:");
    case cutOff:
        return TRANS("Only the beginning can be played, the rest is damaged:");
    }
    jassertfalse;
    return {};
}

} // namespace

BackingTrackPanel::BackingTrackPanel(BackingTrackPlayer& backingTrackPlayer)
    : player(backingTrackPlayer) {
    setTitle(TRANS("Backing track"));
    setUpButtons();
    setUpSliders();
    setUpTuning();
    volumeLabel.setText(TRANS("Volume"), juce::dontSendNotification);
    message.setMinimumHorizontalScale(0.7F);
    time.setJustificationType(juce::Justification::centred);

    // The order is also that of the Tab key.
    const std::array<juce::Component*, 17> children{
        &openButton,
        &message,
        &volumeLabel,
        &volume,
        &playButton,
        &position,
        &time,
        &startButton,
        &loopStart,
        &endButton,
        &loopEnd,
        &loopButton,
        &speedLabel,
        &speed,
        &pitchLabel,
        &pitch,
        &normalButton,
    };
    for (auto* child : children) {
        addAndMakeVisible(child);
    }
    update();
    startTimerHz(updatesPerSecond);
}

void BackingTrackPanel::setUpButtons() {
    openButton.setButtonText(TRANS("Open file"));
    openButton.onClick = [this] { chooseFile(); };
    playButton.onClick = [this] {
        player.setPlaying(!player.isPlaying());
        update();
    };
    startButton.setButtonText(TRANS("Loop from"));
    startButton.setTooltip(TRANS("Repeat from the place that is playing now"));
    startButton.onClick = [this] {
        player.setLoopStart(player.state().positionSeconds);
        update();
    };
    endButton.setButtonText(TRANS("Loop to"));
    endButton.setTooltip(TRANS("Repeat up to the place that is playing now"));
    endButton.onClick = [this] {
        player.setLoopEnd(player.state().positionSeconds);
        player.setLooping(true);
        update();
    };
    loopButton.setButtonText(TRANS("Loop"));
    loopButton.onClick = [this] {
        player.setLooping(loopButton.getToggleState());
        update();
    };
}

void BackingTrackPanel::setUpSliders() {
    volume.setSliderStyle(juce::Slider::LinearHorizontal);
    volume.setTextBoxStyle(juce::Slider::TextBoxRight, false, volumeTextWidth, rowHeight);
    volume.setRange(BackingTrackPlayer::lowestVolumeDb, BackingTrackPlayer::highestVolumeDb, 0.5);
    volume.setDoubleClickReturnValue(true, BackingTrackState::defaultVolumeDb);
    volume.setTextValueSuffix(" dB");
    volume.setTitle(TRANS("Backing track volume"));
    volume.setWantsKeyboardFocus(true);
    volume.onValueChange = [this] { player.setVolume(static_cast<float>(volume.getValue())); };

    position.onValueChange = [this] { player.seek(position.getValue()); };

    for (auto* slider : {&loopStart, &loopEnd}) {
        slider->setSliderStyle(juce::Slider::IncDecButtons);
        slider->setTextBoxStyle(juce::Slider::TextBoxLeft, false, loopTextWidth, rowHeight);
        slider->setWantsKeyboardFocus(true);
        slider->textFromValueFunction = [](double seconds) { return timeText(seconds, true); };
        slider->valueFromTextFunction = secondsFromText;
    }
    loopStart.setTitle(TRANS("Start of the loop"));
    loopStart.onValueChange = [this] {
        player.setLoopStart(loopStart.getValue());
        update();
    };
    loopEnd.setTitle(TRANS("End of the loop"));
    loopEnd.onValueChange = [this] {
        player.setLoopEnd(loopEnd.getValue());
        update();
    };
}

void BackingTrackPanel::setUpTuning() {
    speedLabel.setText(TRANS("Speed"), juce::dontSendNotification);
    speed.setTitle(TRANS("Speed"));
    speed.setTooltip(TRANS("Changes the speed, but not the pitch"));
    speed.setTextBoxStyle(juce::Slider::TextBoxRight, false, speedTextWidth, rowHeight);
    speed.setRange(TrackTuning::lowestSpeed, TrackTuning::highestSpeed, 1.0);
    speed.setDoubleClickReturnValue(true, TrackTuning::normalSpeed);
    speed.setTextValueSuffix(" %");

    pitchLabel.setText(TRANS("Pitch"), juce::dontSendNotification);
    pitch.setTitle(TRANS("Pitch"));
    pitch.setTooltip(TRANS("Changes the pitch, but not the speed"));
    pitch.setTextBoxStyle(juce::Slider::TextBoxRight, false, pitchTextWidth, rowHeight);
    pitch.setRange(-TrackTuning::largestShift, TrackTuning::largestShift, 1.0);
    pitch.setDoubleClickReturnValue(true, 0.0);
    pitch.textFromValueFunction = [](double value) {
        const int semitones = juce::roundToInt(value);
        return (semitones > 0 ? "+" : "") + juce::String{semitones} + " " + TRANS("semitones");
    };
    pitch.updateText();

    for (auto* slider : {&speed, &pitch}) {
        slider->setSliderStyle(juce::Slider::LinearHorizontal);
        slider->setWantsKeyboardFocus(true);
        slider->onValueChange = [this] { applyTuning(); };
    }
    normalButton.setButtonText(TRANS("Normal"));
    normalButton.setTooltip(TRANS("Back to the speed and pitch of the recording"));
    normalButton.onClick = [this] {
        player.setTuning({});
        update();
    };
}

void BackingTrackPanel::applyTuning() {
    player.setTuning({
        .speedPercent = juce::roundToInt(speed.getValue()),
        .semitones = juce::roundToInt(pitch.getValue()),
    });
    update();
}

void BackingTrackPanel::updateTuning(TrackTuning tuning) {
    speed.setValue(tuning.speedPercent, juce::dontSendNotification);
    pitch.setValue(tuning.semitones, juce::dontSendNotification);
    normalButton.setEnabled(speed.isEnabled() && !tuning.isNormal());
}

void BackingTrackPanel::chooseFile() {
    const auto current = player.state().file;
    const auto folder = current == juce::File{}
                            ? juce::File::getSpecialLocation(juce::File::userMusicDirectory)
                            : current.getParentDirectory();
    fileChooser = std::make_unique<juce::FileChooser>(
        TRANS("Choose a backing track"), folder, TrackDecoder::filePattern()
    );
    constexpr int browserFlags =
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    fileChooser->launchAsync(browserFlags, [this](const juce::FileChooser& chooser) {
        if (const auto file = chooser.getResult(); file != juce::File{}) {
            player.open(file);
            update();
        }
    });
}

void BackingTrackPanel::update() {
    const auto status = player.status();
    const auto state = player.state();
    const bool hasTrack = status.file != juce::File{};

    message.setText(messageFor(status), juce::dontSendNotification);
    playButton.setButtonText(player.isPlaying() ? TRANS("Pause") : TRANS("Play"));
    const std::array<juce::Component*, 9> needTrack{
        &playButton,
        &position,
        &startButton,
        &loopStart,
        &endButton,
        &loopEnd,
        &loopButton,
        &speed,
        &pitch,
    };
    for (auto* child : needTrack) {
        child->setEnabled(hasTrack);
    }
    volume.setValue(state.volumeDb, juce::dontSendNotification);
    updateTuning(state.tuning);

    const double seconds = hasTrack ? state.positionSeconds : 0.0;
    time.setText(
        timeText(seconds, false) + " / " + timeText(status.lengthSeconds, false),
        juce::dontSendNotification
    );
    if (!position.isMouseButtonDown()) {
        position.setRange(0.0, std::max(status.lengthSeconds, 1.0));
        position.setValue(seconds, juce::dontSendNotification);
    }
    updateLoop(state, status.lengthSeconds);
}

void BackingTrackPanel::updateLoop(const BackingTrackState& state, double lengthSeconds) {
    const double end = state.loopEndSeconds.value_or(lengthSeconds);
    for (auto* slider : {&loopStart, &loopEnd}) {
        slider->setRange(0.0, std::max(lengthSeconds, 1.0), loopStepSeconds);
    }
    loopStart.setValue(state.loopStartSeconds, juce::dontSendNotification);
    loopEnd.setValue(end, juce::dontSendNotification);
    loopButton.setToggleState(state.isLooping, juce::dontSendNotification);
    position.showLoop(
        state.isLooping ? juce::Range<double>{state.loopStartSeconds, end} : juce::Range<double>{}
    );
}

juce::String BackingTrackPanel::messageFor(const BackingTrackPlayer::Status& status) {
    const unsigned blockCount = player.blocksPlayed();
    const bool isSilent = player.isPlaying() && blockCount == lastBlockCount;
    updatesWithoutSound = isSilent ? updatesWithoutSound + 1 : 0;
    lastBlockCount = blockCount;

    if (status.opening != juce::File{}) {
        return TRANS("Opening") + " " + status.opening.getFileName();
    }
    if (status.problem != TrackProblem::none) {
        return problemText(status.problem) + " " + status.problemFile.getFileName();
    }
    if (status.file == juce::File{}) {
        return TRANS("Play along with a WAV, FLAC, OGG or MP3 file");
    }
    if (updatesWithoutSound >= updatesUntilWarning) {
        return TRANS("Switch \"Sound on\" to hear the track");
    }
    return status.file.getFileName();
}

void BackingTrackPanel::resized() {
    auto area = getLocalBounds().reduced(padding);
    auto fileRow = area.removeFromTop(rowHeight);
    openButton.setBounds(fileRow.removeFromLeft(buttonWidth));
    volume.setBounds(fileRow.removeFromRight(volumeWidth));
    volumeLabel.setBounds(fileRow.removeFromRight(volumeLabelWidth));
    message.setBounds(fileRow);

    area.removeFromTop(rowGap);
    auto playRow = area.removeFromTop(rowHeight);
    playButton.setBounds(playRow.removeFromLeft(buttonWidth));
    time.setBounds(playRow.removeFromRight(timeWidth));
    position.setBounds(playRow);

    area.removeFromTop(rowGap);
    auto loopRow = area.removeFromTop(rowHeight);
    startButton.setBounds(loopRow.removeFromLeft(buttonWidth));
    loopStart.setBounds(loopRow.removeFromLeft(loopTimeWidth));
    loopRow.removeFromLeft(padding);
    endButton.setBounds(loopRow.removeFromLeft(buttonWidth));
    loopEnd.setBounds(loopRow.removeFromLeft(loopTimeWidth));
    loopRow.removeFromLeft(padding);
    loopButton.setBounds(loopRow.removeFromLeft(buttonWidth));

    area.removeFromTop(rowGap);
    auto tuningRow = area.removeFromTop(rowHeight);
    speedLabel.setBounds(tuningRow.removeFromLeft(tuningLabelWidth));
    speed.setBounds(tuningRow.removeFromLeft(speedWidth));
    tuningRow.removeFromLeft(padding);
    pitchLabel.setBounds(tuningRow.removeFromLeft(tuningLabelWidth));
    pitch.setBounds(tuningRow.removeFromLeft(pitchWidth));
    normalButton.setBounds(tuningRow.removeFromRight(buttonWidth));
}

} // namespace valtor::standalone
