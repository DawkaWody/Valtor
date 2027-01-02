#include "ui/variations/VariationText.h"

#include "ui/units/CategoryStyle.h"

#include <cmath>

namespace valtor::ui {

namespace {

juce::String textFor(const engine::ParameterDescription& knob, float value) {
    if (!knob.choices.empty()) {
        return translated(knob.choices[static_cast<std::size_t>(std::lround(value))]);
    }
    constexpr float firstWithoutDecimals = 100.0F;
    return std::abs(value) >= firstWithoutDecimals ? juce::String{juce::roundToInt(value)}
                                                   : juce::String{value, 1};
}

juce::String textFor(const model::ControlChange& change) {
    if (change.knob == nullptr) {
        return change.after == 0.0F ? TRANS("switched off") : TRANS("switched on");
    }
    const auto& knob = *change.knob;
    const auto arrow = juce::String::fromUTF8(" \xe2\x86\x92 ");
    const auto unit =
        knob.unitOfMeasure.empty() ? juce::String{} : " " + translated(knob.unitOfMeasure);
    return translated(knob.name) + " " + textFor(knob, change.before) + arrow +
           textFor(knob, change.after) + unit;
}

} // namespace

juce::String textFor(const model::Variation& variation, const std::vector<model::UnitInfo>& units) {
    juce::StringArray parts;
    for (const auto& unit : units) {
        juce::StringArray changes;
        for (const auto& change : variation.changes) {
            if (change.unit == unit.instanceId) {
                changes.add(textFor(change));
            }
        }
        if (!changes.isEmpty()) {
            parts.add(translated(unit.description->name) + ": " + changes.joinIntoString(", "));
        }
    }
    return parts.joinIntoString(". ") + ".";
}

} // namespace valtor::ui
