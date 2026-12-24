#include "plugin/HostAutomation.h"

#include "engine/core/ParameterPosition.h"

#include <cmath>

namespace valtor::plugin {

namespace {

/// Smaller differences come from converting between positions and values.
constexpr float smallestChange = 1e-5F;

juce::String toJuce(std::string_view text) {
    return juce::String::fromUTF8(text.data(), static_cast<int>(text.size()));
}

} // namespace

HostAutomation::HostAutomation(Slots slotParameters, model::RigController& rigController)
    : parameters(slotParameters)
    , rig(rigController) {}

bool HostAutomation::followRig() {
    std::array<std::optional<AutomationParameter::Target>, engine::numAutomationSlots> targets;
    std::array<float, engine::numAutomationSlots> positions{};
    for (const auto& unit : rig.units()) {
        const auto knobs = unit.description->parameters;
        for (std::size_t i = 0; i < unit.automationSlots.size(); ++i) {
            const int slot = unit.automationSlots[i];
            if (slot == engine::noAutomationSlot) {
                continue;
            }
            const auto index = static_cast<std::size_t>(slot);
            const auto* knob = i < knobs.size() ? &knobs[i] : nullptr;
            const auto name = knob != nullptr ? toJuce(knob->name) : juce::String{"On"};
            targets[index] = {
                .name = toJuce(unit.description->name) + ": " + name, .parameter = knob
            };
            const float switchPosition = unit.isBypassed ? 0.0F : 1.0F;
            positions[index] = knob != nullptr ? engine::positionOfValue(*knob, unit.parameters[i])
                                               : switchPosition;
        }
    }

    bool haveNamesChanged = false;
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        haveNamesChanged = parameters[i]->setTarget(targets[i]) || haveNamesChanged;
        if (targets[i] && std::abs(parameters[i]->get() - positions[i]) > smallestChange) {
            parameters[i]->setValueNotifyingHost(positions[i]);
        }
    }
    return haveNamesChanged;
}

void HostAutomation::applyTo(engine::RigPlayer& player) const noexcept {
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        player.setAutomation(static_cast<int>(i), parameters[i]->get());
    }
}

AutomationParameter& HostAutomation::parameterFor(int slot) const {
    return *parameters.at(static_cast<std::size_t>(slot));
}

void HostAutomation::beginMove(int slot) {
    parameterFor(slot).beginChangeGesture();
}

void HostAutomation::move(int slot, float position) {
    parameterFor(slot).setValueNotifyingHost(position);
}

void HostAutomation::endMove(int slot) {
    parameterFor(slot).endChangeGesture();
}

} // namespace valtor::plugin
