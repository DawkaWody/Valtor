#pragma once

#include "model/rig/RigController.h"
#include "ui/units/AutomationHost.h"
#include "ui/units/MicrophonePanel.h"
#include "ui/units/ParameterEdits.h"
#include "ui/units/ParameterKnob.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace valtor::ui {

/// Shows one unit large, with every knob and a description of its sound.
class UnitEditor final : public juce::Component {
public:
    /// Without a DAW there is no automation host.
    UnitEditor(model::RigController& rigController, AutomationHost* automationHost);

    /// Shows this unit, or an invitation to add one if there is none.
    void show(const std::optional<model::UnitInfo>& unit);

    /// Follows changes made elsewhere, such as by the DAW.
    void updateValues(const model::UnitInfo& unit);

    /// Assigns a knob, or the switch after the last knob, to a free automation
    /// slot, or frees its slot.
    void toggleAutomation(int index);

    /// Lets the shown unit play a file, or says why it can't.
    void loadFile(const juce::File& file);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    /// Called after each finished change, so that the host can mark the project
    /// as changed.
    std::function<void()> onEdited;

private:
    struct Knob {
        int index;
        std::unique_ptr<ParameterKnob> component;
    };

    void showControls(const model::UnitInfo& unit);
    [[nodiscard]] static bool isUsed(const model::UnitInfo& unit, int index);
    void addKnob(const ParameterEdits& edits, const model::UnitInfo& unit, int index);
    void showAutomationMenu();
    void showFile(const model::UnitInfo& unit);
    /// Units and their files belong to all scenes. With more than one in use, the
    /// buttons that change them say so.
    void updateSharedButtons();
    void showFileMessage(const juce::String& text, const juce::String& hint, bool isWarning);
    void chooseFile();
    void layOutKnobs(juce::Rectangle<int> area);
    void notifyEdited() const;

    model::RigController& rig;
    AutomationHost* automation;
    std::optional<model::InstanceId> shownUnit;
    juce::Colour colour;
    engine::FileKind fileKind = engine::FileKind::none;
    bool isPathMix = false;
    bool isSharedByScenes = false;

    juce::Label name;
    juce::Label soundHint;
    juce::Label circuitHint;
    juce::ToggleButton onButton;
    juce::TextButton removeButton;
    juce::TextButton automateButton;
    std::vector<Knob> knobs;
    /// Replaces the knobs of a cabinet with movable microphones.
    std::unique_ptr<MicrophonePanel> microphonePanel;

    juce::Label fileLabel;
    juce::TextButton loadButton;
    juce::TextButton builtInButton;
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UnitEditor)
};

} // namespace valtor::ui
