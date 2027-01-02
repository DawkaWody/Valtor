#include "engine/amp/TriodeCurve.h"

#include "engine/dsp/RootFinding.h"

#include <cmath>

namespace valtor::engine {

namespace {

/// The table begins where the tube is off. Grid current keeps the grid from going higher
/// than this.
constexpr double maximumGridVolts = 4.0;
constexpr std::size_t numTablePoints = 2049;

/// The current at which tube and load resistor agree.
double loadLineCurrent(const TriodeCircuit& circuit, double gridVolts, double cathodeVolts) {
    const double available = circuit.supplyVolts - cathodeVolts;
    return findRootOfRising(0.0, available / circuit.plateOhms, [&](double current) {
        return current -
               triodePlateCurrent(circuit.tube, available - current * circuit.plateOhms, gridVolts);
    });
}

double findIdleCathodeVolts(const TriodeCircuit& circuit) {
    return findRootOfRising(0.0, -circuit.tube.cutoffVolts, [&](double volts) {
        return volts - circuit.cathodeOhms * loadLineCurrent(circuit, -volts, volts);
    });
}

/// The cathode is taken as resting at its idle voltage here. It moves by about a
/// volt, which is negligible next to the voltage across the tube.
LookupCurve makeCurrentTable(const TriodeCircuit& circuit) {
    const double cathodeVolts = findIdleCathodeVolts(circuit);
    return {circuit.tube.cutoffVolts, maximumGridVolts, numTablePoints, [&](double gridVolts) {
                return loadLineCurrent(circuit, gridVolts, cathodeVolts);
            }};
}

} // namespace

double triodePlateCurrent(const TriodeModel& tube, double plateVolts, double gridVolts) {
    if (plateVolts <= 0.0) {
        return 0.0;
    }
    const double inner =
        tube.kp * (1.0 / tube.mu + gridVolts / std::sqrt(tube.kvb + plateVolts * plateVolts));
    const double effectiveVolts = plateVolts / tube.kp * std::log1p(std::exp(inner));
    return 2.0 * std::pow(effectiveVolts, tube.exponent) / tube.kg1;
}

TriodeCurve::TriodeCurve(const TriodeCircuit& triodeCircuit)
    : parts(triodeCircuit)
    , current(makeCurrentTable(triodeCircuit))
    // Solved again from the table, so that the stage is perfectly still at idle.
    , idleCathode(findRootOfRising(0.0, -parts.tube.cutoffVolts, [&](double volts) {
        return volts - parts.cathodeOhms * current(-volts);
    })) {}

} // namespace valtor::engine
