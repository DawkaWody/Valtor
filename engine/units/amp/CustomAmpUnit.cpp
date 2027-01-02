#include "engine/units/amp/CustomAmpUnit.h"

#include "engine/units/amp/AmpParameters.h"

#include <array>

namespace valtor::engine {

namespace {

using amp_parameters::knob;

constexpr std::array<std::string_view, 5> tags{"clean", "crunch", "high-gain", "tube", "custom"};

/// A sound between the two finished amps to start from.
constexpr AmpParts firstParts{
    .preamp = PreampKind::crunch,
    .toneStack = ToneStackKind::british,
    .powerTube = PowerTube::el34,
};

constexpr std::array parameters{
    knob("gain", "Gain", 5.0F),
    knob("bass", "Bass", 5.0F),
    knob("mid", "Mid", 5.0F),
    knob("treble", "Treble", 5.0F),
    knob("presence", "Presence", 3.0F),
    knob("master", "Master", 5.0F),
    knob("level", "Level", 5.0F),
    amp_parameters::preamp(firstParts.preamp),
    amp_parameters::preampTube(firstParts.preampTube),
    amp_parameters::toneStack(firstParts.toneStack),
    amp_parameters::powerTube(firstParts.powerTube),
    amp_parameters::bias(),
    amp_parameters::sag(),
    amp_parameters::transformer(firstParts.transformer),
};

/// In the order of the parameters.
constexpr std::array controls{
    AmpControl::gain,
    AmpControl::bass,
    AmpControl::mid,
    AmpControl::treble,
    AmpControl::presence,
    AmpControl::master,
    AmpControl::level,
    AmpControl::preamp,
    AmpControl::preampTube,
    AmpControl::toneStack,
    AmpControl::powerTube,
    AmpControl::bias,
    AmpControl::sag,
    AmpControl::transformer,
};
static_assert(controls.size() == parameters.size());

constexpr std::array preamps{PreampKind::clean, PreampKind::crunch, PreampKind::highGain};

constexpr UnitDescription customAmpDescription{
    .id = "amp.custom",
    .name = "Custom Amp",
    .category = UnitCategory::amp,
    .soundHint = "Your own amp, from clean to high gain. Choose its parts and save it.",
    .circuitHint = "Combines the sections of classic tube amps, which differ in tubes and tone.",
    .tags = tags,
    .parameters = parameters,
};

} // namespace

CustomAmpUnit::CustomAmpUnit()
    : TubeAmpUnit({
          .description = customAmpDescription,
          .controls = controls,
          .preamps = preamps,
          .parts = firstParts,
          .gainTaper = 0.1,
          .masterTaper = 0.15,
      }) {}

const UnitDescription& CustomAmpUnit::staticDescription() noexcept {
    return customAmpDescription;
}

} // namespace valtor::engine
