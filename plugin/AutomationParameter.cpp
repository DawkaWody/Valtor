#include "plugin/AutomationParameter.h"

#include "engine/core/ParameterPosition.h"

namespace valtor::plugin {

namespace {

constexpr int parameterVersion = 1;
constexpr float switchPoint = 0.5F;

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
    const float number = text.getFloatValue();
    return current ? engine::positionOfValue(*current->parameter, number)
                   : juce::jlimit(0.0F, 1.0F, number);
}

} // namespace valtor::plugin
