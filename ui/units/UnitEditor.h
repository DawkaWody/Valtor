#pragma once

#include "model/rig/RigController.h"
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
    explicit UnitEditor(model::RigController& rigController);

    /// Shows this unit, or an invitation to add one if there is none.
    void show(const std::optional<model::UnitInfo>& unit);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    /// Called after each finished change, so that the host can mark the project
    /// as changed.
    std::function<void()> onEdited;

private:
    void addKnob(const model::UnitInfo& unit, int index);
    void showFile(const model::UnitInfo& unit);
    void chooseFile();
    void loadFile(const juce::File& file);
    void layOutKnobs(juce::Rectangle<int> area);
    void notifyEdited() const;

    model::RigController& rig;
    std::optional<model::InstanceId> shownUnit;
    juce::Colour colour;

    juce::Label name;
    juce::Label soundHint;
    juce::Label circuitHint;
    juce::ToggleButton onButton;
    juce::TextButton removeButton;
    std::vector<std::unique_ptr<ParameterKnob>> knobs;

    juce::Label fileLabel;
    juce::TextButton loadButton;
    juce::TextButton builtInButton;
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UnitEditor)
};

} // namespace valtor::ui
