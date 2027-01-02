#pragma once

#include "model/rig/RigController.h"
#include "ui/modulators/StepLevels.h"
#include "ui/units/ParameterKnob.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace valtor::ui {

/// The settings of one modulator, made from its description.
class ModulatorControls final : public juce::Component {
public:
    ModulatorControls(model::RigController& rigController, const model::ModulatorInfo& modulator);

    /// Follows changes made elsewhere, such as undo.
    void update(const model::ModulatorInfo& modulator);

    /// The control of a setting, or nothing for the levels of a sequencer.
    [[nodiscard]] juce::Component* controlFor(int index) const;

    [[nodiscard]] StepLevels& stepLevels() { return levels; }

    void resized() override;

    /// Called after each finished change.
    std::function<void()> onEdited;

private:
    struct Choice {
        int index = 0;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::ComboBox> menu;
    };

    struct Knob {
        int index = 0;
        std::unique_ptr<ParameterKnob> component;
    };

    void addChoice(int index, const engine::ParameterDescription& description);
    void addKnob(int index, const engine::ParameterDescription& description);
    void change(int index, float value) const;
    void notifyEdited() const;

    model::RigController& rig;
    int number;
    engine::ModulatorKind kind;
    std::vector<Choice> choices;
    std::vector<Knob> knobs;
    StepLevels levels;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulatorControls)
};

} // namespace valtor::ui
