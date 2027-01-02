#include "engine/amp/CleanPreamp.h"

namespace valtor::engine {

namespace {

// Part values of a 1960s American combo.
constexpr TriodeInput inputStageParts{
    .sourceOhms = 34e3, // Two 68 kOhm resistors in parallel at the input jack.
    .couplingFarads = 22e-9,
    .gridLeakOhms = 1e6,
    .cathodeFarads = 25e-6,
};
constexpr TriodeInput secondStageParts{
    .sourceOhms = 100e3,
    .couplingFarads = 22e-9,
    .gridLeakOhms = 1e6,
    .cathodeFarads = 25e-6,
};

} // namespace

CleanTubes::CleanTubes(PreampTube tube)
    : curve(
          TriodeCircuit{
              .supplyVolts = 270.0,
              .plateOhms = 100e3,
              .cathodeOhms = 1500.0,
              .tube = modelOf(tube),
          }
      ) {}

CleanPreamp::CleanPreamp(const CleanTubes& tubes, ToneStackKind toneStackKind) noexcept
    : inputStage(tubes.curve, inputStageParts)
    , toneStack(toneStackKind)
    , secondStage(tubes.curve, secondStageParts) {}

void CleanPreamp::prepare(double sampleRate) noexcept {
    inputStage.prepare(sampleRate);
    toneStack.prepare(sampleRate);
    secondStage.prepare(sampleRate);
}

void CleanPreamp::reset() noexcept {
    inputStage.reset();
    toneStack.reset();
    secondStage.reset();
}

} // namespace valtor::engine
