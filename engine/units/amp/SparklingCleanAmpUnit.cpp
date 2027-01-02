#include "engine/units/amp/SparklingCleanAmpUnit.h"

#include "engine/units/amp/AmpParameters.h"

#include <array>

namespace valtor::engine {

namespace {

using amp_parameters::knob;

constexpr std::array<std::string_view, 5> tags{"clean", "bright", "tube", "american", "vintage"};

/// The sound that the user approved.
constexpr AmpParts stockParts{
    .preamp = PreampKind::clean,
    .toneStack = ToneStackKind::american,
};

constexpr std::array parameters{
    knob("volume", "Volume", 3.5F),
    knob("bass", "Bass", 5.0F),
    knob("mid", "Mid", 5.0F),
    knob("treble", "Treble", 5.0F),
    knob("presence", "Presence", 3.0F),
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
    AmpControl::master,
    AmpControl::preampTube,
    AmpControl::toneStack,
    AmpControl::powerTube,
    AmpControl::bias,
    AmpControl::sag,
    AmpControl::transformer,
};
static_assert(controls.size() == parameters.size());

constexpr std::array preamps{PreampKind::clean};

constexpr UnitDescription sparklingCleanDescription{
    .id = "amp.sparklingClean",
    .name = "Sparkling Clean Amp",
    .category = UnitCategory::amp,
    .soundHint = "Clear and lively with deep bass and glassy highs. Breaks up gently when loud.",
    .circuitHint = "Based on 1960s American combo circuits.",
    .tags = tags,
    .parameters = parameters,
};

} // namespace

SparklingCleanAmpUnit::SparklingCleanAmpUnit()
    : TubeAmpUnit({
          .description = sparklingCleanDescription,
          .controls = controls,
          .preamps = preamps,
          .parts = stockParts,
          .gainTaper = 0.15,
          .masterTaper = 0.15,
      }) {}

const UnitDescription& SparklingCleanAmpUnit::staticDescription() noexcept {
    return sparklingCleanDescription;
}

} // namespace valtor::engine
