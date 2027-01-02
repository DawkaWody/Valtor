#include "engine/units/amp/ModernHighGainAmpUnit.h"

#include "engine/units/amp/AmpParameters.h"

#include <array>

namespace valtor::engine {

namespace {

using amp_parameters::knob;

constexpr std::array<std::string_view, 5> tags{"high-gain", "metal", "lead", "tube", "modern"};

/// The sound that the user approved.
constexpr AmpParts stockParts{
    .preamp = PreampKind::highGain,
    .toneStack = ToneStackKind::british,
};

constexpr std::array parameters{
    knob("gain", "Gain", 6.0F),
    knob("bass", "Bass", 5.0F),
    knob("mid", "Mid", 6.0F),
    knob("treble", "Treble", 4.0F),
    knob("presence", "Presence", 3.0F),
    knob("depth", "Depth", 5.0F),
    knob("master", "Master", 5.0F),
    amp_parameters::preampTube(stockParts.preampTube),
    amp_parameters::toneStack(stockParts.toneStack),
    amp_parameters::powerTube(stockParts.powerTube),
    amp_parameters::bias(),
    amp_parameters::sag(),
    amp_parameters::transformer(stockParts.transformer),
};

/// In the order of the parameters.
constexpr std::array controls{
    AmpControl::gain,
    AmpControl::bass,
    AmpControl::mid,
    AmpControl::treble,
    AmpControl::presence,
    AmpControl::depth,
    AmpControl::master,
    AmpControl::preampTube,
    AmpControl::toneStack,
    AmpControl::powerTube,
    AmpControl::bias,
    AmpControl::sag,
    AmpControl::transformer,
};
static_assert(controls.size() == parameters.size());

constexpr std::array preamps{PreampKind::highGain};

constexpr UnitDescription modernHighGainDescription{
    .id = "amp.modernHighGain",
    .name = "Modern High-gain Amp",
    .category = UnitCategory::amp,
    .soundHint = "Tight and saturated, for heavy rhythm and singing leads. Cleans up little.",
    .circuitHint = "Based on four-stage tube heads from the late 1980s and after.",
    .tags = tags,
    .parameters = parameters,
};

} // namespace

ModernHighGainAmpUnit::ModernHighGainAmpUnit()
    : TubeAmpUnit({
          .description = modernHighGainDescription,
          .controls = controls,
          .preamps = preamps,
          .parts = stockParts,
          .gainTaper = 0.1,
          .masterTaper = 0.15,
      }) {}

const UnitDescription& ModernHighGainAmpUnit::staticDescription() noexcept {
    return modernHighGainDescription;
}

} // namespace valtor::engine
