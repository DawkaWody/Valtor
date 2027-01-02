#include "ui/units/KnobMenu.h"

#include "ui/modulators/ModulatorStyle.h"
#include "ui/units/CategoryStyle.h"

namespace valtor::ui {

juce::PopupMenu makeKnobMenu(const ParameterEdits& edits, int index) {
    juce::PopupMenu menu;
    if (edits.canBeAutomated()) {
        menu.addItem(
            TRANS("Move with your DAW"),
            true,
            edits.automationSlot(index) != engine::noAutomationSlot,
            [edits, index] { edits.toggleAutomation(index); }
        );
        menu.addSeparator();
    }
    const auto modulators = edits.modulators();
    for (const auto& modulator : modulators) {
        menu.addItem(
            TRANS("Move with") + " " + nameOfModulator(modulator.number, modulator.kind),
            true,
            edits.isModulatedBy(index, modulator.number),
            [edits, index, number = modulator.number] { edits.toggleModulation(index, number); }
        );
    }
    const bool isFull = modulators.size() >= std::size_t{engine::numModulators};
    for (int i = 0; i < engine::numModulatorKinds; ++i) {
        const auto kind = static_cast<engine::ModulatorKind>(i);
        menu.addItem(
            TRANS("New modulator:") + " " + translated(engine::descriptionOf(kind).name),
            !isFull,
            false,
            [edits, index, kind] { edits.addModulator(index, kind); }
        );
    }
    return menu;
}

void connectKnobMenu(ParameterKnob& knob, const ParameterEdits& edits, int index) {
    if (!engine::canBeModulated(edits.description(index))) {
        return;
    }
    knob.onMenuRequested = [&knob, edits, index] {
        makeKnobMenu(edits, index)
            .showMenuAsync(
                juce::PopupMenu::Options().withTargetComponent(knob).withDeletionCheck(knob)
            );
    };
}

} // namespace valtor::ui
