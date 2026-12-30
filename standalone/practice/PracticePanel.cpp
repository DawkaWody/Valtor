#include "standalone/practice/PracticePanel.h"

#include "ui/theme/Colours.h"

#include <algorithm>
#include <array>
#include <initializer_list>

namespace valtor::standalone {

namespace {

constexpr int rowHeight = 32;
constexpr int gap = 6;
constexpr int wideButtonWidth = 130;
constexpr int buttonWidth = 90;
constexpr int tempoWidth = 150;
constexpr int tempoTextWidth = 80;
constexpr int beatsWidth = 100;
constexpr int delayLabelWidth = 130;
constexpr int startLabelWidth = 44;
constexpr int startWidth = 160;
constexpr int wholeBarsWidth = 108;

constexpr int updatesPerSecond = 30;
/// Longer than any block.
constexpr int updatesUntilSilent = 10;

constexpr auto tempoKey = "metronomeTempo";
constexpr auto beatsKey = "metronomeBeats";
constexpr auto metronomeVolumeKey = "metronomeVolume";
constexpr auto looperVolumeKey = "looperVolume";
constexpr auto startKey = "looperStart";
constexpr auto wholeBarsKey = "looperWholeBars";

/// The choices for the start. A count-in has its number of bars plus one, because
/// zero would mean that nothing is chosen.
constexpr int startAtOnceId = 1;
constexpr int startOnFirstNoteId = 100;
constexpr std::array countInBars{1, 2, 4};

bool isStartId(int id) {
    return id == startAtOnceId || id == startOnFirstNoteId ||
           std::ranges::any_of(countInBars, [id](int bars) { return id == startAtOnceId + bars; });
}

void describe(juce::Button& button, const juce::String& text, const juce::String& hint) {
    button.setButtonText(text);
    button.setTooltip(hint);
    button.setHelpText(hint);
}

} // namespace

PracticePanel::PracticePanel(const PracticeServices& practiceServices)
    : services(practiceServices)
    , lastBlockCount(practiceServices.looper.blockCount())
    , updatesWithoutSound(updatesUntilSilent) {
    setUpMetronome();
    setUpDelays();
    setUpLooper();
    for (auto* control : std::initializer_list<juce::Component*>{
             &metronomeButton, &tempo,         &tapButton,          &beats,        &metronomeVolume,
             &delayLabel,      &quarterButton, &dottedEighthButton, &eighthButton, &lights,
             &nextButton,      &stopButton,    &undoButton,         &clearButton,  &looperVolume,
             &startLabel,      &start,         &wholeBars,          &status,
         }) {
        addAndMakeVisible(control);
    }
    update();
    startTimerHz(updatesPerSecond);
}

double PracticePanel::savedNumber(const char* key, juce::Range<double> range, double other) {
    const double saved = services.settings.getDoubleValue(key, other);
    // Written this way round, it also refuses a damaged number.
    return saved >= range.getStart() && saved <= range.getEnd() ? saved : other;
}

void PracticePanel::setUpVolume(
    juce::Slider& slider, const juce::String& title, juce::Range<double> range
) {
    slider.setSliderStyle(juce::Slider::LinearBar);
    slider.setRange(range, 0.5);
    slider.textFromValueFunction = [lowest = range.getStart()](double value) {
        return TRANS("Volume") + " " +
               (value <= lowest ? TRANS("off") : juce::String(value, 1) + " dB");
    };
    slider.valueFromTextFunction = [](const juce::String& text) {
        return text.retainCharacters("0123456789.-").getDoubleValue();
    };
    slider.updateText();
    slider.setColour(juce::Slider::trackColourId, ui::colours::outline); // Keeps the text readable.
    slider.setTitle(title);
    slider.setTooltip(title);
    slider.setWantsKeyboardFocus(true);
}

void PracticePanel::setUpMetronome() {
    describe(
        metronomeButton, TRANS("Metronome (M)"), TRANS("Switches the clicks on and off. Key: M")
    );
    metronomeButton.onClick = [this] { toggleMetronome(); };

    const juce::Range tempoRange{TempoGrid::minimumTempo, TempoGrid::maximumTempo};
    tempo.setSliderStyle(juce::Slider::IncDecButtons);
    tempo.setTextBoxStyle(juce::Slider::TextBoxLeft, false, tempoTextWidth, rowHeight);
    tempo.setRange(tempoRange, 1.0);
    tempo.setTextValueSuffix(" BPM");
    tempo.setTitle(TRANS("Tempo"));
    tempo.setTooltip(TRANS("Tempo in beats per minute"));
    tempo.setWantsKeyboardFocus(true);
    tempo.onValueChange = [this] {
        services.metronome.setTempo(tempo.getValue());
        services.settings.setValue(tempoKey, tempo.getValue());
    };
    tempo.setValue(
        savedNumber(tempoKey, tempoRange, Metronome::defaultTempo), juce::dontSendNotification
    );
    services.metronome.setTempo(tempo.getValue());

    describe(tapButton, TRANS("Tap (T)"), TRANS("Press it in time to set the tempo. Key: T"));
    tapButton.setTriggeredOnMouseDown(true); // The moment of the press counts.
    tapButton.onClick = [this] { tapTempo(); };

    beats.addItem(TRANS("No accent"), 1);
    for (int count = 2; count <= TempoGrid::maximumBeatsPerBar; ++count) {
        beats.addItem(juce::String{count} + " " + TRANS("beats"), count);
    }
    beats.setTitle(TRANS("Beats per bar"));
    beats.setTooltip(TRANS("Beats per bar. The first is accented."));
    beats.onChange = [this] {
        services.metronome.setBeatsPerBar(beats.getSelectedId());
        services.settings.setValue(beatsKey, beats.getSelectedId());
    };
    beats.setSelectedId(
        juce::roundToInt(savedNumber(
            beatsKey, {1.0, TempoGrid::maximumBeatsPerBar}, Metronome::defaultBeatsPerBar
        )),
        juce::dontSendNotification
    );
    services.metronome.setBeatsPerBar(beats.getSelectedId());

    const juce::Range<double> volumes{Metronome::minimumVolumeDb, Metronome::maximumVolumeDb};
    setUpVolume(metronomeVolume, TRANS("Volume of the metronome"), volumes);
    metronomeVolume.onValueChange = [this] {
        services.metronome.setVolumeDb(static_cast<float>(metronomeVolume.getValue()));
        services.settings.setValue(metronomeVolumeKey, metronomeVolume.getValue());
    };
    metronomeVolume.setValue(
        savedNumber(metronomeVolumeKey, volumes, Metronome::defaultVolumeDb),
        juce::dontSendNotification
    );
    services.metronome.setVolumeDb(static_cast<float>(metronomeVolume.getValue()));
}

void PracticePanel::setUpDelays() {
    const auto hint =
        TRANS("Sets all delays in this scene to the tempo once. Undo brings the old times back.");
    describe(quarterButton, TRANS("Quarter"), hint);
    describe(dottedEighthButton, TRANS("Dotted eighth"), hint);
    describe(eighthButton, TRANS("Eighth"), hint);
    quarterButton.setTitle(TRANS("Set delays to quarter notes"));
    dottedEighthButton.setTitle(TRANS("Set delays to dotted eighth notes"));
    eighthButton.setTitle(TRANS("Set delays to eighth notes"));
    quarterButton.onClick = [this] { setDelays(model::EchoLength::quarter); };
    dottedEighthButton.onClick = [this] { setDelays(model::EchoLength::dottedEighth); };
    eighthButton.onClick = [this] { setDelays(model::EchoLength::eighth); };
    delayLabel.setText(TRANS("Set delays to"), juce::dontSendNotification);
}

void PracticePanel::setUpLooper() {
    nextButton.setTriggeredOnMouseDown(true); // The moment of the press counts.
    stopButton.setTriggeredOnMouseDown(true);
    nextButton.onClick = [this] { send(Looper::Command::next); };
    stopButton.onClick = [this] { send(Looper::Command::stopOrPlay); };
    undoButton.onClick = [this] { send(Looper::Command::undo); };
    clearButton.onClick = [this] { send(Looper::Command::clear); };
    describe(
        undoButton,
        TRANS("Undo (U)"),
        TRANS("Removes the last overdub, or brings a cleared loop back. Key: U")
    );
    describe(clearButton, TRANS("Clear (X)"), TRANS("Removes the loop. Key: X"));

    const juce::Range<double> volumes{Looper::minimumVolumeDb, Looper::maximumVolumeDb};
    setUpVolume(looperVolume, TRANS("Volume of the loop"), volumes);
    looperVolume.onValueChange = [this] {
        services.looper.setVolumeDb(static_cast<float>(looperVolume.getValue()));
        services.settings.setValue(looperVolumeKey, looperVolume.getValue());
    };
    looperVolume.setValue(savedNumber(looperVolumeKey, volumes, 0.0), juce::dontSendNotification);
    services.looper.setVolumeDb(static_cast<float>(looperVolume.getValue()));

    startLabel.setText(TRANS("Start"), juce::dontSendNotification);
    start.addItem(TRANS("At once"), startAtOnceId);
    for (const int bars : countInBars) {
        const auto unit = bars == 1 ? TRANS("bar count-in") : TRANS("bars count-in");
        start.addItem(juce::String{bars} + " " + unit, startAtOnceId + bars);
    }
    start.addItem(TRANS("On the first note"), startOnFirstNoteId);
    start.setTitle(TRANS("Start of the loop"));
    start.setTooltip(TRANS("When recording begins after you press Record"));
    const int savedStart = services.settings.getIntValue(startKey, startAtOnceId);
    start.setSelectedId(
        isStartId(savedStart) ? savedStart : startAtOnceId, juce::dontSendNotification
    );
    start.onChange = [this] {
        services.settings.setValue(startKey, start.getSelectedId());
        applyStart();
    };
    applyStart();

    const auto barsHint =
        TRANS("Makes the loop a whole number of bars long, in the tempo of the metronome");
    describe(wholeBars, TRANS("Whole bars"), barsHint);
    wholeBars.setToggleState(
        services.settings.getBoolValue(wholeBarsKey, false), juce::dontSendNotification
    );
    wholeBars.onClick = [this] {
        services.looper.setWholeBars(wholeBars.getToggleState());
        services.settings.setValue(wholeBarsKey, wholeBars.getToggleState());
    };
    services.looper.setWholeBars(wholeBars.getToggleState());
    status.setMinimumHorizontalScale(0.7F);
}

void PracticePanel::applyStart() {
    if (start.getSelectedId() == startOnFirstNoteId) {
        services.looper.startCue().setStartOnFirstNote();
    } else {
        services.looper.startCue().setCountInBars(start.getSelectedId() - startAtOnceId);
    }
}

bool PracticePanel::keyPressed(const juce::KeyPress& key) {
    const auto modifiers = key.getModifiers();
    if (modifiers.isCtrlDown() || modifiers.isAltDown() || modifiers.isCommandDown()) {
        return false;
    }
    const int code = key.getKeyCode();
    if (code == heldKey && juce::KeyPress::isKeyCurrentlyDown(code)) {
        return true; // The keyboard repeats a key that is held down.
    }
    if (!runShortcut(juce::CharacterFunctions::toLowerCase(static_cast<juce::juce_wchar>(code)))) {
        return false;
    }
    heldKey = code;
    return true;
}

bool PracticePanel::runShortcut(juce::juce_wchar letter) {
    switch (letter) {
    case 'm':
        toggleMetronome();
        return true;
    case 't':
        tapTempo();
        return true;
    case 'l':
        send(Looper::Command::next);
        return true;
    case 'k':
        send(Looper::Command::stopOrPlay);
        return true;
    case 'u':
        send(Looper::Command::undo);
        return true;
    case 'x':
        send(Looper::Command::clear);
        return true;
    default:
        return false;
    }
}

void PracticePanel::toggleMetronome() {
    services.metronome.setOn(!services.metronome.isOn());
    update();
}

void PracticePanel::tapTempo() {
    if (const auto tapped = taps.tap(juce::Time::getMillisecondCounterHiRes())) {
        tempo.setValue(*tapped, juce::sendNotificationSync);
    }
}

void PracticePanel::setDelays(model::EchoLength length) {
    const int numDelays = model::setDelaysToTempo(services.rig, tempo.getValue(), length);
    if (numDelays > 0) {
        services.history.record(services.rig.snapshot());
    }
    delayLabel.setText(
        numDelays > 0 ? TRANS("Set delays to") : TRANS("No delay in the rig"),
        juce::dontSendNotification
    );
}

void PracticePanel::send(Looper::Command command) {
    // Without sound, the command would wait and surprise the user later.
    if (updatesWithoutSound < updatesUntilSilent) {
        services.looper.send(command);
    }
}

void PracticePanel::update() {
    if (heldKey != 0 && !juce::KeyPress::isKeyCurrentlyDown(heldKey)) {
        heldKey = 0;
    }
    const auto blockCount = services.looper.blockCount();
    updatesWithoutSound =
        blockCount != lastBlockCount ? 0 : std::min(updatesWithoutSound + 1, updatesUntilSilent);
    lastBlockCount = blockCount;

    metronomeButton.setToggleState(services.metronome.isOn(), juce::dontSendNotification);
    lights.show(services.metronome.beatsPerBar(), services.metronome.soundingBeat());

    const auto state = services.looper.state();
    updateLooperButtons(state);
    status.setText(looperText(state), juce::dontSendNotification);
    const bool isRecording = state == LooperState::recording || state == LooperState::overdubbing;
    status.setColour(
        juce::Label::textColourId, isRecording ? ui::colours::warning : ui::colours::text
    );
}

void PracticePanel::updateLooperButtons(LooperState state) {
    const auto nextText = [state] {
        switch (state) {
        case LooperState::empty:
            return TRANS("Record (L)");
        case LooperState::waiting:
            return TRANS("Cancel (L)");
        case LooperState::recording:
        case LooperState::stopped:
            return TRANS("Play (L)");
        case LooperState::playing:
            return TRANS("Overdub (L)");
        case LooperState::overdubbing:
            return TRANS("End overdub (L)");
        }
        return juce::String{};
    }();
    const auto nextHint = TRANS("Records, then plays, then adds layers. Key: L");
    describe(nextButton, nextText, nextHint);
    const bool isStopped = state == LooperState::stopped;
    describe(
        stopButton,
        isStopped ? TRANS("Play (K)") : TRANS("Stop (K)"),
        TRANS("Stops the loop, or plays it from its start. Key: K")
    );

    const bool hasSound = updatesWithoutSound < updatesUntilSilent;
    nextButton.setEnabled(hasSound);
    stopButton.setEnabled(hasSound && state != LooperState::empty);
    undoButton.setEnabled(hasSound && services.looper.canUndo());
    clearButton.setEnabled(hasSound && state != LooperState::empty);
}

juce::String PracticePanel::looperText(LooperState state) const {
    if (updatesWithoutSound >= updatesUntilSilent) {
        return TRANS("Turn the sound on to use the looper");
    }
    const auto seconds = [](double time) { return juce::String(time, 1) + " s"; };
    const auto length = seconds(services.looper.lengthSeconds());
    const auto progress = "  " + seconds(services.looper.positionSeconds()) + " / " + length;
    switch (state) {
    case LooperState::empty:
        return TRANS("No loop. Longest:") + " " + seconds(Looper::maximumSeconds);
    case LooperState::waiting: {
        const int beatsLeft = services.looper.startCue().beatsLeft();
        return beatsLeft > 0 ? TRANS("Starts in") + " " + juce::String{beatsLeft}
                             : TRANS("Waiting for the first note");
    }
    case LooperState::recording:
        return TRANS("Recording") + "  " + length;
    case LooperState::playing:
        return TRANS("Playing") + progress;
    case LooperState::overdubbing:
        return TRANS("Overdubbing") + progress;
    case LooperState::stopped:
        return TRANS("Stopped") + "  " + length;
    }
    return {};
}

void PracticePanel::resized() {
    auto area = getLocalBounds();
    const auto nextRow = [&area] {
        const auto row = area.removeFromTop(rowHeight);
        area.removeFromTop(gap);
        return row;
    };
    const auto place = [](juce::Rectangle<int>& row, juce::Component& control, int width) {
        control.setBounds(row.removeFromLeft(width));
        row.removeFromLeft(gap);
    };

    auto row = nextRow();
    place(row, metronomeButton, wideButtonWidth);
    place(row, tempo, tempoWidth);
    place(row, tapButton, buttonWidth);
    place(row, beats, beatsWidth);
    metronomeVolume.setBounds(row);

    row = nextRow();
    place(row, delayLabel, delayLabelWidth);
    place(row, quarterButton, buttonWidth);
    place(row, dottedEighthButton, buttonWidth);
    place(row, eighthButton, buttonWidth);
    lights.setBounds(row);

    row = nextRow();
    place(row, nextButton, wideButtonWidth);
    place(row, stopButton, buttonWidth);
    place(row, undoButton, buttonWidth);
    place(row, clearButton, buttonWidth);
    looperVolume.setBounds(row);

    row = nextRow();
    place(row, startLabel, startLabelWidth);
    place(row, start, startWidth);
    place(row, wholeBars, wholeBarsWidth);
    status.setBounds(row);
}

} // namespace valtor::standalone
