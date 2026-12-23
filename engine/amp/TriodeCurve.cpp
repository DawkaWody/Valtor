#include "engine/amp/TriodeCurve.h"

#include "engine/dsp/RootFinding.h"

#include <cmath>

namespace valtor::engine {

namespace {

/// Grid voltages covered by the table. The tube is off below, and grid current
/// keeps the grid from going higher.
constexpr double minimumGridVolts = -8.0;
constexpr double maximumGridVolts = 4.0;
constexpr std::size_t numTablePoints = 2049;

/// Koren's plate current equation with his 12AX7 parameters.
double korenPlateCurrent(double plateVolts, double gridVolts) {
    constexpr double mu = 100.0;
    constexpr double exponent = 1.4;
    constexpr double kg1 = 1060.0;
    constexpr double kp = 600.0;
    constexpr double kvb = 300.0;
    if (plateVolts <= 0.0) {
        return 0.0;
    }
    const double inner = kp * (1.0 / mu + gridVolts / std::sqrt(kvb + plateVolts * plateVolts));
    const double effectiveVolts = plateVolts / kp * std::log1p(std::exp(inner));
    return 2.0 * std::pow(effectiveVolts, exponent) / kg1;
}

/// The current at which tube and load resistor agree.
double loadLineCurrent(const TriodeCircuit& circuit, double gridVolts, double cathodeVolts) {
    const double available = circuit.supplyVolts - cathodeVolts;
    return findRootOfRising(0.0, available / circuit.plateOhms, [&](double current) {
        return current - korenPlateCurrent(available - current * circuit.plateOhms, gridVolts);
    });
}

double findIdleCathodeVolts(const TriodeCircuit& circuit) {
    return findRootOfRising(0.0, -minimumGridVolts, [&](double volts) {
        return volts - circuit.cathodeOhms * loadLineCurrent(circuit, -volts, volts);
    });
}

/// The cathode is taken as resting at its idle voltage here. It moves by about a
/// volt, which is negligible next to the voltage across the tube.
LookupCurve makeCurrentTable(const TriodeCircuit& circuit) {
    const double cathodeVolts = findIdleCathodeVolts(circuit);
    return {minimumGridVolts, maximumGridVolts, numTablePoints, [&](double gridVolts) {
                return loadLineCurrent(circuit, gridVolts, cathodeVolts);
            }};
}

} // namespace

TriodeCurve::TriodeCurve(const TriodeCircuit& triodeCircuit)
    : parts(triodeCircuit)
    , current(makeCurrentTable(triodeCircuit))
    // Solved again from the table, so that the stage is perfectly still at idle.
    , idleCathode(findRootOfRising(0.0, -minimumGridVolts, [&](double volts) {
        return volts - parts.cathodeOhms * current(-volts);
    })) {}

} // namespace valtor::engine
