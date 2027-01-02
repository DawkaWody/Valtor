#include "engine/amp/ColdClipper.h"

#include "engine/amp/TriodeCurve.h"
#include "engine/dsp/RootFinding.h"

namespace valtor::engine {

namespace {

/// Below, the tube is off. Above is more than the stage before can deliver.
constexpr double minimumGridVolts = -20.0;
constexpr double maximumGridVolts = 140.0;
constexpr std::size_t numTablePoints = 8193;

LookupCurve makePlateTable(const ColdClipperCircuit& circuit) {
    const double totalOhms = circuit.plateOhms + circuit.cathodeOhms;
    return {minimumGridVolts, maximumGridVolts, numTablePoints, [&](double gridVolts) {
                const double current =
                    findRootOfRising(0.0, circuit.supplyVolts / totalOhms, [&](double amperes) {
                        return amperes - triodePlateCurrent(
                                             circuit.tube,
                                             circuit.supplyVolts - amperes * totalOhms,
                                             gridVolts - amperes * circuit.cathodeOhms
                                         );
                    });
                return -current * circuit.plateOhms;
            }};
}

} // namespace

ColdClipper::ColdClipper(const ColdClipperCircuit& circuit)
    : curve(makePlateTable(circuit))
    , idleOutput(curve(0.0)) {}

} // namespace valtor::engine
