#pragma once

#include "engine/amp/TubeTypes.h"
#include "engine/dsp/LookupCurve.h"

namespace valtor::engine {

/// A triode and the parts around it, whose large cathode resistor nearly turns it off.
struct ColdClipperCircuit {
    double supplyVolts;
    double plateOhms;
    double cathodeOhms;
    TriodeModel tube = modelOf(PreampTube::tube12ax7);
};

/// A triode stage that amplifies little, but cuts one half of the wave off sharply.
/// This gives cascaded high-gain amps their dense, tight distortion.
///
/// The cathode resistor has no capacitor across it, so the cathode follows the grid.
/// Grid current therefore never flows at the voltages of a preamp, and the stage
/// has no memory. See R. Kuehnel's analysis of such a stage in "Guitar Amplifier
/// Electronics" (https://ampbooks.com/mobile/classic-circuits/soldano-slo/).
class ColdClipper {
public:
    /// Solves the circuit for many voltages, so never create one on the audio thread.
    explicit ColdClipper(const ColdClipperCircuit& circuit);

    /// Takes volts at the grid and returns volts around the idle plate voltage. The
    /// output is inverted and exactly zero for zero.
    [[nodiscard]] double process(double gridVolts) const noexcept {
        return curve(gridVolts) - idleOutput;
    }

private:
    LookupCurve curve;
    double idleOutput;
};

} // namespace valtor::engine
