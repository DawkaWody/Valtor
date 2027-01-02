#pragma once

#include "engine/amp/LinearNetwork.h"

namespace valtor::engine {

/// Part values of a treble, mid and bass network.
struct ToneStackParts {
    double trebleOhms;
    double bassOhms;
    double midOhms;
    double slopeOhms;
    double trebleFarads;
    double bassFarads;
    double midFarads;
};

/// The passive tone network of classic American and British amps, for one channel.
///
/// This is the circuit and the bilinear discretisation of D. T. Yeh and J. O.
/// Smith, "Discretization of the '59 Fender Bassman Tone Stack", DAFx-06. Their
/// direct-form filter would click while knobs turn, so this version solves the
/// same circuit with the capacitor voltages as its memory. The frequency response is
/// identical.
class ToneStack {
public:
    explicit ToneStack(const ToneStackParts& stackParts) noexcept;

    /// Call setControls afterwards.
    void prepare(double sampleRate) noexcept { network.prepare(sampleRate); }

    void reset() noexcept { network.reset(); }

    /// Electrical positions of the three potentiometers, 0 to 1.
    void setControls(double treble, double mid, double bass) noexcept;

    [[nodiscard]] double process(double input) noexcept { return network.process(input); }

private:
    ToneStackParts parts;
    LinearNetwork<3> network;
};

} // namespace valtor::engine
