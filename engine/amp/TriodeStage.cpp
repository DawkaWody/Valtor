#include "engine/amp/TriodeStage.h"

namespace valtor::engine {

namespace {

/// Resistance from grid to cathode once the grid conducts, the same for all
/// tubes in Koren's triode model.
constexpr double conductingGridOhms = 2000.0;

} // namespace

TriodeStage::TriodeStage(const TriodeCurve& triodeCurve, const TriodeInput& inputParts) noexcept
    : curve(&triodeCurve)
    , input(inputParts)
    , gridConductance(1.0 / (inputParts.sourceOhms + conductingGridOhms))
    , leakConductance(1.0 / inputParts.gridLeakOhms)
    , cathodeConductance(1.0 / triodeCurve.circuit().cathodeOhms) {
    reset();
}

void TriodeStage::prepare(double sampleRate) noexcept {
    couplingStep = 1.0 / (sampleRate * input.couplingFarads);
    cathodeStep = 1.0 / (sampleRate * input.cathodeFarads);
    reset();
}

void TriodeStage::reset() noexcept {
    // The grid draws a trace of current at idle only if the bias is tiny, which
    // no sensible circuit has, so the coupling capacitor starts empty.
    couplingVolts = 0.0;
    cathodeVolts = curve->idleCathodeVolts();
}

} // namespace valtor::engine
