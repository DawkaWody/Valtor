#include "engine/amp/CrunchPreamp.h"

namespace valtor::engine {

namespace {

// Part values in the style of British heads from the late 1960s, rounded. The small
// capacitors at the first tube keep bass out of the distortion. We replaced the second
// tube's missing cathode capacitor by a small one, which adds some gain in the highs.
constexpr double supplyVolts = 300.0;
constexpr TriodeInput firstStageParts{
    .sourceOhms = 68e3,
    .couplingFarads = 22e-9,
    .gridLeakOhms = 1e6,
    .cathodeFarads = 0.68e-6,
};
constexpr TriodeInput secondStageParts{
    .sourceOhms = 470e3,
    .couplingFarads = 4.7e-9,
    .gridLeakOhms = 1e6,
    .cathodeFarads = 0.68e-6,
};
/// The gain knob's resistors with the capacitance of the second tube. An estimate.
constexpr double firstTrebleFrequency = 7000.0;

} // namespace

CrunchTubes::CrunchTubes(PreampTube tube)
    : first(
          TriodeCircuit{
              .supplyVolts = supplyVolts,
              .plateOhms = 100e3,
              .cathodeOhms = 2700.0,
              .tube = modelOf(tube),
          }
      )
    , second(
          TriodeCircuit{
              .supplyVolts = supplyVolts,
              .plateOhms = 100e3,
              .cathodeOhms = 820.0,
              .tube = modelOf(tube),
          }
      ) {}

CrunchPreamp::CrunchPreamp(const CrunchTubes& tubes, ToneStackKind toneStackKind) noexcept
    : firstStage(tubes.first, firstStageParts)
    , secondStage(tubes.second, secondStageParts)
    , toneStack(toneStackKind) {}

void CrunchPreamp::prepare(double sampleRate) noexcept {
    firstStage.prepare(sampleRate);
    firstTreble.prepare(sampleRate, firstTrebleFrequency);
    secondStage.prepare(sampleRate);
    toneStack.prepare(sampleRate);
}

void CrunchPreamp::reset() noexcept {
    firstStage.reset();
    firstTreble.reset();
    secondStage.reset();
    toneStack.reset();
}

} // namespace valtor::engine
