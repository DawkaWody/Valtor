#include "ui/MainView.h"

#include "model/rig/ParameterIds.h"
#include "ui/theme/Colours.h"

namespace valtor::ui {

namespace {

constexpr int margin = 12;
constexpr int toolbarHeight = 28;
constexpr int toolbarButtonWidth = 80;
constexpr int toolbarGap = 8;
constexpr int levelsHeight = 110;
constexpr int levelsWidth = 110;
constexpr int scenesHeight = 28;
constexpr int chainHeight = 110;
constexpr int tunerWidth = 360;
constexpr int modulatorsButtonWidth = 92;
constexpr int modulatorsButtonHeight = 26;
constexpr int updatesPerSecond = 30;

} // namespace

MainView::MainView(
    juce::AudioProcessorValueTreeState& parameters,
    const EditingServices& editing,
    const SoundSources& sources
)
    : rig(editing.rig)
    , history(editing.history)
    , shownRevision(editing.rig.structureRevision())
    , quality(editing.quality, editing.automation != nullptr)
    , input(TRANS("Input"), parameters, model::parameter_ids::inputLevel, sources.inputPeak)
    , output(TRANS("Output"), parameters, model::parameter_ids::outputLevel, sources.outputPeak)
    , tuner(sources.tuner)
    , chain(editing.rig)
    , unitEditor(editing.rig, editing.automation)
    , modulators(editing.rig)
    , browser(editing.rig, editing.libraryFolder) {
    chain.onSelectionChanged = [this] {
        showSelectedUnit();
        // A loaded preset also changes the selection, but the user may want to
        // try the next one.
        if (!isRefreshing) {
            setBrowserOpen(false);
        }
    };
    chain.onAddRequested = [this] {
        browser.showPage(BrowserView::Page::units);
        setBrowserOpen(true);
    };
    browser.onUnitChosen = [this](std::string_view unitId) {
        chain.addUnit(unitId);
        setBrowserOpen(false);
    };
    browser.onAmpChosen = [this](const model::UnitState& amp) {
        chain.addUnit(amp);
        setBrowserOpen(false);
    };
    browser.onAmpSavingCancelled = [this] { setBrowserOpen(false); };
    unitEditor.onSaveRequested = [this](const model::UnitInfo& unit) {
        setBrowserOpen(true);
        browser.saveAmp(unit);
    };
    browser.onPresetLoaded = [this] { recordEdit(); };
    browseButton.setButtonText(TRANS("Browse"));
    browseButton.onClick = [this] {
        browser.showPage(browser.page());
        setBrowserOpen(!browser.isVisible());
    };
    modulators.onEdited = [this] { recordEdit(); };
    modulatorsButton.setButtonText(TRANS("Modulators"));
    modulatorsButton.setTooltip(TRANS("Let something move the knobs while you play"));
    modulatorsButton.onClick = [this] { setModulatorsOpen(!modulators.isVisible()); };
    scenes.onSelected = [this](int scene) { selectScene(scene); };
    scenes.onCopied = [this](int scene) {
        rig.copySceneTo(scene);
        recordEdit();
        updateScenes();
    };
    scenes.onRenamed = [this](int scene, const juce::String& name) {
        rig.renameScene(scene, name.toStdString());
        recordEdit();
        updateScenes();
    };
    chain.onEdited = [this] { recordEdit(); };
    unitEditor.onEdited = [this] { recordEdit(); };
    undoButton.setButtonText(TRANS("Undo"));
    undoButton.onClick = [this] { goTo(history.undo()); };
    redoButton.setButtonText(TRANS("Redo"));
    redoButton.onClick = [this] { goTo(history.redo()); };
    setWantsKeyboardFocus(true);
    addAndMakeVisible(undoButton);
    addAndMakeVisible(redoButton);
    addAndMakeVisible(quality);
    addAndMakeVisible(browseButton);
    addChildComponent(browser);
    addAndMakeVisible(input);
    addAndMakeVisible(output);
    addAndMakeVisible(tuner);
    addAndMakeVisible(modulatorsButton); // In the corner of the tuner, so it comes later.
    addChildComponent(modulators);
    addAndMakeVisible(scenes);
    addAndMakeVisible(chain);
    addAndMakeVisible(unitEditor);
    showSelectedUnit();
    updateScenes();
    updateHistoryButtons();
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

void MainView::updateSelectedUnit() {
    for (const auto& unit : rig.units()) {
        if (unit.instanceId == chain.selectedUnit()) {
            unitEditor.updateValues(unit);
        }
    }
}

void MainView::showRig() {
    shownRevision = rig.structureRevision();
    const juce::ScopedValueSetter<bool> refreshing{isRefreshing, true};
    chain.refresh();
}

void MainView::recordEdit() {
    history.record(rig.snapshot());
    if (onRigEdited) {
        onRigEdited();
    }
}

void MainView::selectScene(int scene) {
    const bool hasRigChanged = rig.selectScene(scene);
    if (onSceneSelected) {
        onSceneSelected();
    }
    if (hasRigChanged) {
        recordEdit();
    }
    updateScenes();
}

void MainView::updateScenes() {
    const auto current = rig.scenes();
    history.followScene(current.selected); // The DAW may have switched as well.
    scenes.update(current);
}

void MainView::goTo(const std::optional<model::RigSnapshot>& snapshot) {
    if (snapshot) {
        rig.restoreSnapshot(*snapshot);
        if (onRigEdited) {
            onRigEdited();
        }
    }
}

void MainView::setBrowserOpen(bool shouldBeOpen) {
    browser.setVisible(shouldBeOpen);
    modulators.setVisible(false);
    unitEditor.setVisible(!shouldBeOpen);
    browseButton.setToggleState(shouldBeOpen, juce::dontSendNotification);
    modulatorsButton.setToggleState(false, juce::dontSendNotification);
}

void MainView::setModulatorsOpen(bool shouldBeOpen) {
    setBrowserOpen(false);
    modulators.update();
    modulators.setVisible(shouldBeOpen);
    unitEditor.setVisible(!shouldBeOpen);
    modulatorsButton.setToggleState(shouldBeOpen, juce::dontSendNotification);
}

void MainView::updateHistoryButtons() {
    undoButton.setEnabled(history.canUndo());
    redoButton.setEnabled(history.canRedo());
}

bool MainView::keyPressed(const juce::KeyPress& key) {
    const auto command = juce::ModifierKeys::commandModifier;
    const auto shift = juce::ModifierKeys::shiftModifier;
    if (key == juce::KeyPress{'z', command, 0}) {
        goTo(history.undo());
        return true;
    }
    if (key == juce::KeyPress{'z', command | shift, 0} || key == juce::KeyPress{'y', command, 0}) {
        goTo(history.redo());
        return true;
    }
    if (const auto scene = SceneBar::sceneForKey(key)) {
        scenes.choose(*scene);
        return true;
    }
    return false;
}

void MainView::timerCallback() {
    // Rebuilding here, and not where the change was made, means that no control
    // is deleted while it is still handling the click that caused the change.
    if (rig.structureRevision() != shownRevision) {
        showRig();
    }
    updateScenes();
    updateHistoryButtons();
    quality.update();
    input.updateMeter();
    output.updateMeter();
    chain.updateTiles();
    updateSelectedUnit();
    if (modulators.isVisible()) {
        modulators.update();
    }
}

void MainView::paint(juce::Graphics& graphics) {
    graphics.fillAll(colours::background);
}

void MainView::resized() {
    auto area = getLocalBounds().reduced(margin);
    auto toolbar = area.removeFromTop(toolbarHeight);
    undoButton.setBounds(toolbar.removeFromLeft(toolbarButtonWidth));
    toolbar.removeFromLeft(toolbarGap);
    redoButton.setBounds(toolbar.removeFromLeft(toolbarButtonWidth));
    browseButton.setBounds(toolbar.removeFromRight(toolbarButtonWidth));
    toolbar.removeFromRight(toolbarGap);
    quality.setBounds(toolbar.removeFromRight(quality.preferredWidth()));
    area.removeFromTop(margin);
    auto levels = area.removeFromTop(levelsHeight);
    input.setBounds(levels.removeFromLeft(levelsWidth));
    output.setBounds(levels.removeFromRight(levelsWidth));
    tuner.setBounds(levels.withSizeKeepingCentre(
        juce::jmin(tunerWidth, levels.getWidth() - 2 * margin), levelsHeight
    ));
    modulatorsButton.setBounds(
        levels.removeFromTop(modulatorsButtonHeight).removeFromRight(modulatorsButtonWidth)
    );
    area.removeFromTop(margin);
    scenes.setBounds(area.removeFromTop(scenesHeight));
    area.removeFromTop(margin);
    chain.setBounds(area.removeFromTop(chainHeight));
    area.removeFromTop(margin);
    unitEditor.setBounds(area);
    browser.setBounds(area);
    modulators.setBounds(area);
}

} // namespace valtor::ui
