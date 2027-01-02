#include "ui/modulators/ModulatorStyle.h"

#include "ui/units/CategoryStyle.h"

namespace valtor::ui {

juce::String nameOfModulator(int number, engine::ModulatorKind kind) {
    return juce::String{number + 1} + " " + translated(engine::descriptionOf(kind).name);
}

juce::String shortNameOfModulator(int number, engine::ModulatorKind kind) {
    auto numberText = juce::String{number + 1} + " ";
    switch (kind) {
    case engine::ModulatorKind::lfo:
        return numberText + TRANS("LFO");
    case engine::ModulatorKind::envelopeFollower:
        return numberText + TRANS("Env");
    case engine::ModulatorKind::stepSequencer:
        return numberText + TRANS("Seq");
    }
    jassertfalse;
    return numberText;
}

juce::String nameOfTarget(const model::UnitInfo& unit, std::size_t knob) {
    return translated(unit.description->name) + ": " +
           translated(unit.description->parameters[knob].name);
}

} // namespace valtor::ui
