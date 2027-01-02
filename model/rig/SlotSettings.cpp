#include "model/rig/SlotSettings.h"

#include <string>
#include <utility>

namespace valtor::model {

namespace {

/// The id under which a knob, or the switch after the last knob, is saved.
std::string controlId(const engine::UnitDescription& description, int index) {
    const auto position = static_cast<std::size_t>(index);
    return position < description.parameters.size()
               ? std::string{description.parameters[position].id}
               : UnitState::switchId;
}

SceneSettings settingsIn(int scene, const engine::UnitSlot& slot) {
    SceneSettings settings{.isBypassed = slot.isBypassedIn(scene), .parameters = {}};
    for (int i = 0; i < slot.switchIndex(); ++i) {
        settings.parameters.emplace(controlId(slot.description(), i), slot.parameterIn(scene, i));
    }
    return settings;
}

void applySettingsIn(int scene, engine::UnitSlot& slot, const SceneSettings& settings) {
    slot.setBypassedIn(scene, settings.isBypassed);
    for (int i = 0; i < slot.switchIndex(); ++i) {
        const auto saved = settings.parameters.find(controlId(slot.description(), i));
        if (saved != settings.parameters.end()) {
            slot.setParameterIn(scene, i, saved->second);
        }
    }
}

} // namespace

UnitState settingsOf(const engine::UnitSlot& slot, const SceneList& scenes) {
    const auto& description = slot.description();
    auto firstScene = settingsIn(0, slot);
    UnitState state{
        .unitId = std::string{description.id},
        .isBypassed = firstScene.isBypassed,
        .parameters = std::move(firstScene.parameters),
        .file = {},
    };
    for (int scene = 1; scene < engine::numScenes; ++scene) {
        if (scenes.isUsed(scene)) {
            state.laterScenes.emplace(scene, settingsIn(scene, slot));
        }
    }
    for (int i = 0; i <= slot.switchIndex(); ++i) {
        if (slot.automationSlot(i) != engine::noAutomationSlot) {
            state.automation.emplace(controlId(description, i), slot.automationSlot(i));
        }
    }
    for (int i = 0; i < slot.switchIndex(); ++i) {
        for (int modulator = 0; modulator < engine::numModulators; ++modulator) {
            if (const auto amount = slot.modulation(i, modulator)) {
                state.modulation[controlId(description, i)][modulator] = *amount;
            }
        }
    }
    return state;
}

void applySettings(engine::UnitSlot& slot, const UnitState& state) {
    const SceneSettings firstScene{.isBypassed = state.isBypassed, .parameters = state.parameters};
    for (int scene = 0; scene < engine::numScenes; ++scene) {
        const auto later = state.laterScenes.find(scene);
        applySettingsIn(scene, slot, later != state.laterScenes.end() ? later->second : firstScene);
    }
}

void applyAutomation(
    engine::UnitSlot& slot, const UnitState& state, std::set<int>& usedAutomationSlots
) {
    for (int i = 0; i <= slot.switchIndex(); ++i) {
        const auto saved = state.automation.find(controlId(slot.description(), i));
        const int wanted =
            saved == state.automation.end() ? engine::noAutomationSlot : saved->second;
        const bool isUsable = wanted >= 0 && wanted < engine::numAutomationSlots &&
                              usedAutomationSlots.insert(wanted).second;
        slot.setAutomationSlot(i, isUsable ? wanted : engine::noAutomationSlot);
    }
}

void copySettings(const engine::UnitSlot& source, engine::UnitSlot& destination) {
    for (int scene = 0; scene < engine::numScenes; ++scene) {
        applySettingsIn(scene, destination, settingsIn(scene, source));
    }
    for (int i = 0; i <= source.switchIndex(); ++i) {
        destination.setAutomationSlot(i, source.automationSlot(i));
    }
    for (int i = 0; i < source.switchIndex(); ++i) {
        for (int modulator = 0; modulator < engine::numModulators; ++modulator) {
            destination.setModulation(i, modulator, source.modulation(i, modulator));
        }
    }
}

} // namespace valtor::model
