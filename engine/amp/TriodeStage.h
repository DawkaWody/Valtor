#pragma once

#include "engine/amp/TriodeCurve.h"

namespace valtor::engine {

/// The parts between a triode's grid and whatever drives it.
struct TriodeInput {
    /// Impedance of the source plus any resistor in front of the grid.
    double sourceOhms;
    double couplingFarads;
    double gridLeakOhms;
    double cathodeFarads;
};

/// One amplifying triode for one channel, with coupling and cathode capacitors.
///
/// When overloaded, the grid draws current and charges the coupling capacitor
/// while the cathode voltage rises. Both shift the bias for a moment, as in a
/// real amp. The output is inverted and in volts around the idle plate voltage.
class TriodeStage {
public:
    /// The curve must outlive the stage.
    TriodeStage(const TriodeCurve& triodeCurve, const TriodeInput& inputParts) noexcept;

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    [[nodiscard]] double process(double inputVolts) noexcept {
        const double gridVolts = inputVolts - couplingVolts;
        const double gridToCathode = gridVolts - cathodeVolts;
        const double gridCurrent = positivePart(gridToCathode) * gridConductance;
        couplingVolts += (gridCurrent + gridVolts * leakConductance) * couplingStep;

        const double plateCurrent =
            curve->plateCurrent(gridToCathode - gridCurrent * input.sourceOhms);
        cathodeVolts += (plateCurrent - cathodeVolts * cathodeConductance) * cathodeStep;
        return (curve->idlePlateCurrent() - plateCurrent) * curve->circuit().plateOhms;
    }

private:
    /// The voltage above zero, with a rounded corner as in a real grid.
    [[nodiscard]] static double positivePart(double volts) noexcept {
        constexpr double cornerVolts = 0.2;
        if (volts <= -cornerVolts) {
            return 0.0;
        }
        if (volts >= cornerVolts) {
            return volts;
        }
        const double aboveCorner = volts + cornerVolts;
        return aboveCorner * aboveCorner / (4.0 * cornerVolts);
    }

    const TriodeCurve* curve;
    TriodeInput input;
    double gridConductance;
    double leakConductance;
    double cathodeConductance;
    double couplingStep = 0.0;
    double cathodeStep = 0.0;
    double couplingVolts = 0.0;
    double cathodeVolts = 0.0;
};

} // namespace valtor::engine
