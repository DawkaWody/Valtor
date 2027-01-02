#pragma once

#include "engine/dsp/DiodePair.h"
#include "engine/dsp/OnePoleHighPass.h"

namespace valtor::engine {

/// Part values of an op-amp stage that clips with diodes in its feedback loop.
struct FeedbackClipperParts {
    /// Resistor and capacitor in series from the inverting input to ground. They
    /// set the gain and keep bass out of the clipping.
    double groundOhms;
    double groundFarads;
    /// Capacitor across the diodes, which softens the highest frequencies.
    double feedbackFarads;
};

/// Non-inverting op-amp stage with two opposed diodes across its feedback
/// resistor, for one channel. It adds the clipped sound to the unclipped input,
/// which keeps the attack of each note.
///
/// The circuit equation is that of D. T. Yeh, J. S. Abel and J. O. Smith,
/// "Simplified, Physically-Informed Models of Distortion and Overdrive Guitar
/// Effects Pedals", DAFx-07. It is solved for every sample with the backward
/// Euler method, which cannot ring when the diodes switch on, and Newton's method.
class FeedbackDiodeClipper {
public:
    explicit FeedbackDiodeClipper(const FeedbackClipperParts& clipperParts) noexcept;

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// The feedback resistor, which is the drive knob. Safe to move while playing.
    void setFeedbackOhms(double ohms) noexcept { feedbackConductance = 1.0 / ohms; }

    /// Silicon diodes at first. Safe to change gradually while playing.
    void setDiodes(const DiodePair& newDiodes) noexcept { diodes = newDiodes; }

    /// Takes and returns volts.
    [[nodiscard]] double process(double inputVolts) noexcept;

private:
    FeedbackClipperParts parts;
    DiodePair diodes = diodePair(DiodeKind::silicon);
    double feedbackConductance = 1.0;
    /// The feedback capacitor behaves like this conductance for one time step.
    double capacitorConductance = 0.0;
    OnePoleHighPass groundPath;
    double diodeVolts = 0.0;
    double previousDiodeVolts = 0.0;
};

/// Voltage across two opposed diodes with a resistor of the given
/// conductance beside them, when the given current flows through all three. A
/// guess near the answer, such as the previous one, saves time.
[[nodiscard]] double diodePairVolts(
    double amperes,
    double conductance,
    double guessVolts,
    const DiodePair& diodes = diodePair(DiodeKind::silicon)
) noexcept;

} // namespace valtor::engine
