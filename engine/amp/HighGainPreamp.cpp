#include "engine/amp/HighGainPreamp.h"

namespace valtor::engine {

namespace {

// The order of the stages and the size of most parts follow R. Kuehnel's analysis of
// a typical four-stage lead channel in "Guitar Amplifier Electronics"
// (https://ampbooks.com/mobile/classic-circuits/soldano-slo/). Values are rounded, and
// those marked as estimates were chosen for this project by measurement.

constexpr double supplyVolts = 350.0;

/// Every tube is replaced together, without changing the parts around them.
TriodeCircuit highGainCircuit(PreampTube tube) noexcept {
    return {
        .supplyVolts = supplyVolts,
        .plateOhms = 220e3,
        .cathodeOhms = 1800.0,
        .tube = modelOf(tube),
    };
}

TriodeCircuit middleCircuit(PreampTube tube) noexcept {
    return {
        .supplyVolts = supplyVolts,
        .plateOhms = 100e3,
        .cathodeOhms = 1800.0,
        .tube = modelOf(tube),
    };
}

ColdClipperCircuit coldClipperCircuit(PreampTube tube) noexcept {
    return {
        .supplyVolts = supplyVolts,
        .plateOhms = 100e3,
        .cathodeOhms = 39e3,
        .tube = modelOf(tube),
    };
}

// The small cathode capacitors leave bass with less gain. The coupling capacitors are
// estimates, smaller than usual: they remove more bass and recover faster after a
// loud attack, which keeps fast low notes separate.
constexpr TriodeInput firstStageParts{
    .sourceOhms = 68e3,
    .couplingFarads = 22e-9,
    .gridLeakOhms = 1e6,
    .cathodeFarads = 0.68e-6,
};
constexpr TriodeInput secondStageParts{
    .sourceOhms = 470e3,
    .couplingFarads = 2.2e-9,
    .gridLeakOhms = 1e6,
    .cathodeFarads = 0.68e-6,
};
constexpr TriodeInput lastStageParts{
    .sourceOhms = 220e3,
    .couplingFarads = 4.7e-9,
    .gridLeakOhms = 330e3,
    .cathodeFarads = 0.68e-6,
};

// Corners of the resistors in front of the grids with the input capacitance of the
// tubes, about 0.1 nF (https://valvewizard.co.uk/gridstopper.html), and of the
// capacitor across the load of the cold clipper. All are estimates.
constexpr double inputTrebleFrequency = 4500.0;
constexpr double secondTrebleFrequency = 5000.0;
constexpr double clipperTrebleFrequency = 2500.0;
/// Coupling capacitor in front of the cold clipper. An estimate.
constexpr double interstageBassFrequency = 100.0;

} // namespace

HighGainTubes::HighGainTubes(PreampTube tube)
    : highGain(highGainCircuit(tube))
    , middle(middleCircuit(tube))
    , coldClipper(coldClipperCircuit(tube)) {}

HighGainPreamp::HighGainPreamp(const HighGainTubes& tubes, ToneStackKind toneStackKind) noexcept
    : firstStage(tubes.highGain, firstStageParts)
    , secondStage(tubes.middle, secondStageParts)
    , coldClipper(&tubes.coldClipper)
    , lastStage(tubes.highGain, lastStageParts)
    , toneStack(toneStackKind) {}

void HighGainPreamp::prepare(double sampleRate) noexcept {
    firstStage.prepare(sampleRate);
    inputTreble.prepare(sampleRate, inputTrebleFrequency);
    secondStage.prepare(sampleRate);
    secondTreble.prepare(sampleRate, secondTrebleFrequency);
    interstageBass.prepare(sampleRate, interstageBassFrequency);
    clipperTreble.prepare(sampleRate, clipperTrebleFrequency);
    lastStage.prepare(sampleRate);
    toneStack.prepare(sampleRate);
}

void HighGainPreamp::reset() noexcept {
    firstStage.reset();
    inputTreble.reset();
    secondStage.reset();
    secondTreble.reset();
    interstageBass.reset();
    clipperTreble.reset();
    lastStage.reset();
    toneStack.reset();
}

} // namespace valtor::engine
