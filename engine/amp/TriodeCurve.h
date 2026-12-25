#pragma once

#include "engine/dsp/LookupCurve.h"

namespace valtor::engine {

/// The parts around a common-cathode triode that set its working point.
struct TriodeCircuit {
    double supplyVolts;
    double plateOhms;
    double cathodeOhms;
};

/// Amperes through a 12AX7 for voltages measured from its cathode, by Norman Koren's
/// triode equation with his parameters (see TriodeCurve).
[[nodiscard]] double triodePlateCurrent(double plateVolts, double gridVolts);

/// Plate current of a 12AX7 with its load resistor, for every grid voltage.
///
/// The tube follows Norman Koren's triode equation ("Improved vacuum tube models
/// for SPICE simulations", 1996, https://www.normankoren.com/Audio/). Finding the
/// point where it meets the load line is slow, so the result is kept in a table.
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
