#pragma once

#include "engine/analysis/PeakMeter.h"
#include "model/history/RigHistory.h"
#include "model/rig/RigController.h"
#include "model/settings/QualitySetting.h"
#include "ui/browser/BrowserView.h"
#include "ui/chain/ChainStrip.h"
#include "ui/components/LevelControl.h"
#include "ui/components/QualityControl.h"
#include "ui/components/TunerView.h"
#include "ui/modulators/ModulatorPanel.h"
#include "ui/scenes/SceneBar.h"
#include "ui/units/UnitEditor.h"
#include "ui/variations/VariationsPanel.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <filesystem>
#include <functional>
#include <optional>

namespace valtor::ui {

/// What the main screen edits.
struct EditingServices {
    model::RigController& rig;
    model::RigHistory& history;
    model::VariationAudition& audition;
    /// Nothing outside a DAW.
    AutomationHost* automation;
    model::QualitySetting& quality;
    /// Holds the user's presets and favourites.
    std::filesystem::path libraryFolder;
};

/// What the main screen shows of the running sound.
struct SoundSources {
    engine::PeakMeter& inputPeak;
    engine::PeakMeter& outputPeak;
    TunerSource tuner;
};

/// The main screen: levels and tuner at the top, the scenes and the chain below,
/// and the selected unit, the modulators, the browser or the variations large at the
/// bottom.
class MainView final : public juce::Component, private juce::Timer {
public:
    MainView(
        juce::AudioProcessorValueTreeState& parameters,
        const EditingServices& editing,
        const SoundSources& sources
    );

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    /// The number keys choose a scene. Ctrl+Z goes back. Ctrl+Shift+Z or Ctrl+Y
    /// goes forward.
    bool keyPressed(const juce::KeyPress& key) override;

    /// Shows the browser in place of the selected unit.
    void setBrowserOpen(bool shouldBeOpen);

    /// Shows the variations in place of the selected unit.
    void setVariationsOpen(bool shouldBeOpen);

    /// Shows the modulators in place of the selected unit.
    void setModulatorsOpen(bool shouldBeOpen);

    [[nodiscard]] ModulatorPanel& modulatorPanel() { return modulators; }

    void selectUnit(model::InstanceId id) { chain.showUnit(id); }

    [[nodiscard]] BrowserView& browserView() { return browser; }

    [[nodiscard]] VariationsPanel& variationsPanel() { return variations; }

    [[nodiscard]] SceneBar& sceneBar() { return scenes; }

    /// Called after each finished change to the rig.
    std::function<void()> onRigEdited;

    /// Called after the user has selected a scene.
    std::function<void()> onSceneSelected;

private:
    void timerCallback() override;
    void showRig();
    void showSelectedUnit();
    void updateSelectedUnit();
    void recordEdit();
    void selectScene(int scene);
    void updateScenes();
    void undo();
    void redo();
    /// Shows one of the components that share the bottom.
    void showAtBottom(const juce::Component& shown);
    void updateShownPanel();
    void goTo(const std::optional<model::RigSnapshot>& snapshot);
    void updateHistoryButtons();

    model::RigController& rig;
    model::RigHistory& history;
    model::VariationAudition& audition;
    int shownRevision;
    bool isRefreshing = false;
    juce::TextButton undoButton;
    juce::TextButton redoButton;
    QualityControl quality;
    juce::TextButton variationsButton;
    juce::TextButton browseButton;
    juce::TextButton modulatorsButton;
    LevelControl input;
    LevelControl output;
    TunerView tuner;
    SceneBar scenes;
    ChainStrip chain;
    UnitEditor unitEditor;
    ModulatorPanel modulators;
    BrowserView browser;
    VariationsPanel variations;
    juce::TooltipWindow tooltips{this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainView)
};

} // namespace valtor::ui
