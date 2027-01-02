#pragma once

#include "model/history/RigHistory.h"
#include "model/rig/DelayTempo.h"
#include "model/rig/RigController.h"
#include "model/variations/VariationAudition.h"
#include "standalone/practice/BeatLights.h"
#include "standalone/practice/LetterKeys.h"
#include "standalone/practice/Looper.h"
#include "standalone/practice/Metronome.h"
#include "standalone/practice/StartChoice.h"
#include "standalone/practice/TapTempo.h"

#include <juce_data_structures/juce_data_structures.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace valtor::standalone {

/// What the practice panel controls. All must outlive it.
struct PracticeServices {
    Metronome& metronome;
    Looper& looper;
    /// Remembers tempo, volumes and choices.
    juce::PropertiesFile& settings;
    model::RigController& rig;
    model::RigHistory& history;
    model::VariationAudition& audition;
};

/// The controls of the metronome and the looper.
class PracticePanel final : public juce::Component, private juce::Timer {
public:
    explicit PracticePanel(const PracticeServices& practiceServices);

    void resized() override;

    /// M, T, L, K, U and X work wherever in the window the focus is, except while
    /// typing. A key that is held down counts once.
    bool keyPressed(const juce::KeyPress& key) override;

    /// Shows what the tools do now. A timer calls this all the time.
    void update();

private:
    void timerCallback() override { update(); }

    void setUpMetronome();
    void setUpDelays();
    void setUpLooper();
    void setUpVolume(juce::Slider& slider, const juce::String& title, juce::Range<double> range);
    [[nodiscard]] double savedNumber(const char* key, juce::Range<double> range, double other);

    [[nodiscard]] bool runShortcut(juce::juce_wchar letter);
    void toggleMetronome();
    void tapTempo();
    void setDelays(model::EchoLength length);
    void send(Looper::Command command);
    void updateLooperButtons(LooperState state);
    [[nodiscard]] juce::String looperText(LooperState state) const;

    PracticeServices services;
    TapTempo taps;
    LetterKeys keys;
    unsigned lastBlockCount;
    int updatesWithoutSound;

    juce::TextButton metronomeButton;
    juce::Slider tempo;
    juce::TextButton tapButton;
    juce::ComboBox beats;
    juce::Slider metronomeVolume;

    juce::Label delayLabel;
    juce::TextButton quarterButton;
    juce::TextButton dottedEighthButton;
    juce::TextButton eighthButton;
    BeatLights lights;

    juce::TextButton nextButton;
    juce::TextButton stopButton;
    juce::TextButton undoButton;
    juce::TextButton clearButton;
    juce::Slider looperVolume;

    juce::Label startLabel;
    StartChoice start;
    juce::ToggleButton wholeBars;
    juce::Label status;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PracticePanel)
};

} // namespace valtor::standalone
