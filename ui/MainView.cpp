#include "ui/MainView.h"

#include "model/rig/ParameterIds.h"
#include "ui/theme/Colours.h"

namespace valtor::ui {

namespace {

constexpr int margin = 12;
constexpr int levelsHeight = 110;
constexpr int levelsWidth = 110;
constexpr int chainHeight = 110;
constexpr int updatesPerSecond = 30;

} // namespace

MainView::MainView(
    juce::AudioProcessorValueTreeState& parameters,
    model::RigController& rigController,
    engine::PeakMeter& inputPeakMeter,
    engine::PeakMeter& outputPeakMeter
)
    : rig(rigController)
    , shownRevision(rigController.structureRevision())
    , input(TRANS("Input"), parameters, model::parameter_ids::inputLevel, inputPeakMeter)
    , output(TRANS("Output"), parameters, model::parameter_ids::outputLevel, outputPeakMeter)
    , chain(rigController)
    , unitEditor(rigController) {
    chain.onSelectionChanged = [this] { showSelectedUnit(); };
    chain.onEdited = [this] { notifyEdited(); };
    unitEditor.onEdited = [this] { notifyEdited(); };
    addAndMakeVisible(input);
    addAndMakeVisible(output);
    addAndMakeVisible(chain);
    addAndMakeVisible(unitEditor);
    showSelectedUnit();
    startTimerHz(updatesPerSecond);
}

void MainView::showSelectedUnit() {
    for (const auto& unit : rig.units()) {
        if (unit.instanceId == chain.selectedUnit()) {
            unitEditor.show(unit);
            return;
        }
    }
    unitEditor.show(std::nullopt);
}

void MainView::showRig() {
    shownRevision = rig.structureRevision();
    chain.refresh();
}

void MainView::notifyEdited() const {
    if (onRigEdited) {
        onRigEdited();
    }
}

void MainView::timerCallback() {
    // Rebuilding here, and not where the change was made, means that no control
    // is deleted while it is still handling the click that caused the change.
    if (rig.structureRevision() != shownRevision) {
        showRig();
    }
    input.updateMeter();
    output.updateMeter();
    chain.updateTiles();
}

void MainView::paint(juce::Graphics& graphics) {
    graphics.fillAll(colours::background);
}

void MainView::resized() {
    auto area = getLocalBounds().reduced(margin);
    auto levels = area.removeFromTop(levelsHeight);
    input.setBounds(levels.removeFromLeft(levelsWidth));
    output.setBounds(levels.removeFromRight(levelsWidth));
    area.removeFromTop(margin);
    chain.setBounds(area.removeFromTop(chainHeight));
    area.removeFromTop(margin);
    unitEditor.setBounds(area);
}

} // namespace valtor::ui
