#pragma once

#include "engine/analysis/PeakMeter.h"
#include "model/rig/RigController.h"
#include "ui/chain/ChainStrip.h"
#include "ui/components/LevelControl.h"
#include "ui/units/UnitEditor.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>

namespace valtor::ui {

/// The main screen: levels at the top, the chain below, and the selected unit
/// large at the bottom.
class MainView final : public juce::Component, private juce::Timer {
public:
    MainView(
        juce::AudioProcessorValueTreeState& parameters,
        model::RigController& rigController,
        engine::PeakMeter& inputPeakMeter,
        engine::PeakMeter& outputPeakMeter
    );

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    /// Called after each finished change to the rig.
    std::function<void()> onRigEdited;

private:
    void timerCallback() override;
    void showRig();
    void showSelectedUnit();
    void notifyEdited() const;

    model::RigController& rig;
    int shownRevision;
    LevelControl input;
    LevelControl output;
    ChainStrip chain;
    UnitEditor unitEditor;
    juce::TooltipWindow tooltips{this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainView)
};

} // namespace valtor::ui
