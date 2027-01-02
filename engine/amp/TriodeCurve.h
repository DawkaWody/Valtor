#pragma once

#include "engine/amp/TubeTypes.h"
#include "engine/dsp/LookupCurve.h"

namespace valtor::engine {

/// A common-cathode triode and the parts that set its working point.
struct TriodeCircuit {
    double supplyVolts;
    double plateOhms;
    double cathodeOhms;
    TriodeModel tube = modelOf(PreampTube::tube12ax7);
};

/// Amperes through a triode for voltages measured from its cathode, by Norman Koren's
/// equation (see TriodeModel).
[[nodiscard]] double
triodePlateCurrent(const TriodeModel& tube, double plateVolts, double gridVolts);

/// Plate current of a triode with its load resistor, for every grid voltage. Finding the
/// point where the tube meets the load line is slow, so the result is kept in a table.
class TriodeCurve {
public:
    /// Never create one on the audio thread.
    explicit TriodeCurve(const TriodeCircuit& triodeCircuit);

    [[nodiscard]] const TriodeCircuit& circuit() const noexcept { return parts; }

    /// Amperes for a voltage between grid and cathode.
    [[nodiscard]] double plateCurrent(double gridToCathodeVolts) const noexcept {
        return current(gridToCathodeVolts);
    }

    /// Cathode voltage when no signal is playing.
    [[nodiscard]] double idleCathodeVolts() const noexcept { return idleCathode; }

    /// Plate current when no signal is playing.
    [[nodiscard]] double idlePlateCurrent() const noexcept { return plateCurrent(-idleCathode); }

private:
    TriodeCircuit parts;
    LookupCurve current;
    double idleCathode;
};

} // namespace valtor::engine
