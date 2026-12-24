#pragma once

#include "engine/analysis/PeakMeter.h"
#include "model/history/RigHistory.h"
#include "model/rig/RigController.h"
#include "ui/chain/ChainStrip.h"
#include "ui/components/LevelControl.h"
#include "ui/components/TunerView.h"
#include "ui/units/UnitEditor.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <optional>

namespace valtor::ui {

/// What the main screen shows of the running sound.
struct SoundSources {
    engine::PeakMeter& inputPeak;
    engine::PeakMeter& outputPeak;
    TunerSource tuner;
};

/// The main screen: levels and tuner at the top, the chain below, and the selected unit
/// large at the bottom.
class MainView final : public juce::Component, private juce::Timer {
public:
    MainView(
        juce::AudioProcessorValueTreeState& parameters,
        model::RigController& rigController,
        model::RigHistory& rigHistory,
        const SoundSources& sources
    );

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    /// Ctrl+Z goes back. Ctrl+Shift+Z or Ctrl+Y goes forward.
    bool keyPressed(const juce::KeyPress& key) override;

    /// Called after each finished change to the rig.
    std::function<void()> onRigEdited;

private:
    void timerCallback() override;
    void showRig();
    void showSelectedUnit();
    void recordEdit();
    void goTo(const std::optional<model::RigSnapshot>& snapshot);
    void updateHistoryButtons();

    model::RigController& rig;
    model::RigHistory& history;
    int shownRevision;
    juce::TextButton undoButton;
    juce::TextButton redoButton;
    LevelControl input;
    LevelControl output;
    TunerView tuner;
    ChainStrip chain;
    UnitEditor unitEditor;
    juce::TooltipWindow tooltips{this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainView)
};

} // namespace valtor::ui
