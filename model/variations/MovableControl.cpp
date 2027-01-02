#include "model/variations/MovableControl.h"

#include "engine/core/ParameterPosition.h"

#include <array>
#include <cmath>

namespace valtor::model {

namespace {

using engine::UnitCategory;

/// Knobs move in steps of half a percent of their turn.
constexpr float stepsPerTurn = 200.0F;
/// Smaller moves than this share of the reach would hardly be worth listening to.
constexpr float smallestShareOfReach = 0.4F;
constexpr float carefulShareOfReach = 1.0F / 3.0F;
/// Echoes stay in rhythm when their time changes by one of these.
constexpr std::array echoFactors{0.5F, 2.0F / 3.0F, 0.75F, 4.0F / 3.0F, 1.5F, 2.0F};

/// A rig without its amp or cabinet would be another rig, and a level unit no effect.
bool isEffect(UnitCategory category) {
    return category != UnitCategory::amp && category != UnitCategory::cabinet &&
           category != UnitCategory::utility;
}

bool isLeftAlone(const UnitInfo& unit, const VariationLimits& limits) {
    return unit.isPathMix || limits.lockedUnits.contains(unit.instanceId);
}

bool belongsToDaw(const UnitInfo& unit, std::size_t control) {
    return unit.automationSlots[control] != engine::noAutomationSlot;
}

/// Turns a knob by a share of its whole turn, the other way if it would hit the end.
float turned(const MovableControl& control, float distance) {
    const float position = engine::positionOfValue(*control.knob, control.value);
    const float wanted = position + distance;
    return engine::valueAtPosition(
        *control.knob, wanted < 0.0F || wanted > 1.0F ? position - distance : wanted
    );
}

float reachOf(const MovableControl& control, float reach) {
    return control.role == ControlRole::careful ? reach * carefulShareOfReach : reach;
}

std::optional<float>
randomEchoTime(const MovableControl& control, float reach, RandomSequence& random) {
    const auto& knob = *control.knob;
    std::vector<float> times;
    for (const float factor : echoFactors) {
        const float time = control.value * factor;
        const float distance =
            engine::positionOfValue(knob, time) - engine::positionOfValue(knob, control.value);
        if (time >= knob.minimum && time <= knob.maximum && std::abs(distance) <= reach) {
            times.push_back(time);
        }
    }
    if (times.empty()) {
        return std::nullopt;
    }
    return times[static_cast<std::size_t>(random.nextIndex(static_cast<int>(times.size())))];
}

float randomChoice(const MovableControl& control, RandomSequence& random) {
    const int numOthers = static_cast<int>(control.knob->choices.size()) - 1;
    const int current = static_cast<int>(std::lround(control.value));
    const int other = random.nextIndex(numOthers);
    return static_cast<float>(other < current ? other : other + 1);
}

float randomTurn(const MovableControl& control, float reach, RandomSequence& random) {
    const float share = smallestShareOfReach + (1.0F - smallestShareOfReach) * random.nextShare();
    const float distance =
        std::floor(reachOf(control, reach) * share * stepsPerTurn) / stepsPerTurn;
    return turned(control, random.nextIndex(2) == 0 ? distance : -distance);
}

} // namespace

ControlChange MovableControl::changeTo(float newValue) const {
    return {.unit = unit, .control = control, .knob = knob, .before = value, .after = newValue};
}

std::vector<MovableControl>
movableControls(std::span<const UnitInfo> units, const VariationLimits& limits) {
    std::vector<MovableControl> controls;
    for (const auto& unit : units) {
        if (isLeftAlone(unit, limits)) {
            continue;
        }
        const auto knobs = unit.description->parameters;
        if (limits.maySwitch && isEffect(unit.description->category) &&
            !belongsToDaw(unit, knobs.size())) {
            controls.push_back({
                .unit = unit.instanceId,
                .control = static_cast<int>(knobs.size()),
                .knob = nullptr,
                .role = ControlRole::onOff,
                .value = unit.isBypassed ? 0.0F : 1.0F,
            });
        }
        for (std::size_t i = 0; i < knobs.size() && !unit.isBypassed; ++i) {
            const auto role = roleOf(*unit.description, knobs[i]);
            if (role == ControlRole::fixed || belongsToDaw(unit, i) ||
                (role == ControlRole::onOff && !limits.maySwitch)) {
                continue;
            }
            controls.push_back({
                .unit = unit.instanceId,
                .control = static_cast<int>(i),
                .knob = &knobs[i],
                .role = role,
                .value = unit.parameters[i],
            });
        }
    }
    return controls;
}

std::optional<ControlChange>
randomMove(const MovableControl& control, float reach, RandomSequence& random) {
    std::optional<float> value;
    switch (control.role) {
    case ControlRole::shaping:
    case ControlRole::careful:
        value = randomTurn(control, reach, random);
        break;
    case ControlRole::echoTime:
        value = randomEchoTime(control, reach, random);
        break;
    case ControlRole::choice:
        value = randomChoice(control, random);
        break;
    case ControlRole::onOff:
        value = control.value < 0.5F ? 1.0F : 0.0F;
        break;
    case ControlRole::fixed:
        break;
    }
    if (!value || *value == control.value) {
        return std::nullopt;
    }
    return control.changeTo(*value);
}

ControlChange farthestMove(const MovableControl& knob, float reach) {
    return knob.changeTo(turned(knob, reachOf(knob, reach)));
}

} // namespace valtor::model
