#include "plugin/AutomationParameter.h"

#include "engine/core/ParameterPosition.h"

namespace valtor::plugin {

namespace {

constexpr int parameterVersion = 1;
constexpr float switchPoint = 0.5F;

/// The names of a list or switch, or nothing for a normal knob.
juce::StringArray choicesOf(const engine::ParameterDescription& parameter) {
    juce::StringArray names;
    for (const auto& choice : parameter.choices) {
        names.add(juce::String::fromUTF8(choice.data(), static_cast<int>(choice.size())));
    }
    return names;
}

} // namespace

AutomationParameter::AutomationParameter(int slot)
    : AudioParameterFloat(
          juce::ParameterID{idFor(slot), parameterVersion},
          "Slot " + juce::String{slot + 1},
          juce::NormalisableRange<float>{0.0F, 1.0F},
          0.0F
      )
    , freeName("Slot " + juce::String{slot + 1}) {}

juce::String AutomationParameter::idFor(int slot) {
    // DAW projects store these, so they never change after release.
    return "automation" + juce::String{slot + 1};
}

bool AutomationParameter::setTarget(const std::optional<Target>& newTarget) {
    const juce::ScopedLock scopedLock{lock};
    if (target == newTarget) {
        return false;
    }
    target = newTarget;
    return true;
}

std::optional<AutomationParameter::Target> AutomationParameter::currentTarget() const {
    const juce::ScopedLock scopedLock{lock};
    return target;
}

juce::String AutomationParameter::getName(int maximumLength) const {
    const auto current = currentTarget();
    return (current ? current->name : freeName).substring(0, maximumLength);
}

juce::String AutomationParameter::getText(float position, int maximumLength) const {
    const auto current = currentTarget();
    juce::String text{position, 2};
    if (current && current->parameter == nullptr) {
        text = position >= switchPoint ? "On" : "Off";
    } else if (current && !current->parameter->choices.empty()) {
        const float choice = engine::valueAtPosition(*current->parameter, position);
        text = choicesOf(*current->parameter)[juce::roundToInt(choice)];
    } else if (current) {
        const auto unit = current->parameter->unitOfMeasure;
        text = juce::String{engine::valueAtPosition(*current->parameter, position), 2} + " " +
               juce::String::fromUTF8(unit.data(), static_cast<int>(unit.size()));
    }
    text = text.trim();
    return maximumLength > 0 ? text.substring(0, maximumLength) : text;
}

float AutomationParameter::getValueForText(const juce::String& text) const {
    const auto current = currentTarget();
    if (current && current->parameter == nullptr) {
        return text.trim().equalsIgnoreCase("on") ? 1.0F : 0.0F;
    }
    if (current) {
        const int choice = choicesOf(*current->parameter).indexOf(text.trim(), true);
        if (choice >= 0) {
            return engine::positionOfValue(*current->parameter, static_cast<float>(choice));
        }
    }
    const float number = text.getFloatValue();
    return current ? engine::positionOfValue(*current->parameter, number)
                   : juce::jlimit(0.0F, 1.0F, number);
}

} // namespace valtor::plugin
