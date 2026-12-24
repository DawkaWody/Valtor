#include "engine/dsp/FeedbackDiodeClipper.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace valtor::engine {

namespace {

// 1N4148 values from the diode maker Nexperia's SPICE model, at room temperature.
constexpr double saturationAmperes = 4.352e-9;
constexpr double thermalVolts = 0.02585;
constexpr double emissionCoefficient = 1.906;
constexpr double diodeSlopeVolts = emissionCoefficient * thermalVolts;

} // namespace

double diodePairVolts(double amperes, double conductance, double guessVolts) noexcept {
    constexpr int maximumIterations = 10;
    // Newton's error shrinks quadratically, so the last step leaves about 0.1 uV.
    constexpr double toleranceVolts = 1e-4;
    constexpr double pairAmperes = 2.0 * saturationAmperes;

    // The circuit is symmetrical, so only positive currents need solving:
    // conductance * v + pairAmperes * sinh(v / diodeSlopeVolts) = current
    const double current = std::abs(amperes);

    double volts = std::max(0.0, amperes < 0.0 ? -guessVolts : guessVolts);
    bool isFromAbove = false;
    for (int i = 0; i < maximumIterations; ++i) {
        const double growth = std::exp(volts / diodeSlopeVolts);
        const double diodeAmperes = 0.5 * pairAmperes * (growth - 1.0 / growth);
        const double diodeConductance =
            0.5 * pairAmperes * (growth + 1.0 / growth) / diodeSlopeVolts;
        const double step =
            (conductance * volts + diodeAmperes - current) / (conductance + diodeConductance);
        if (!isFromAbove && std::abs(step) > 0.5 * diodeSlopeVolts) {
            // The guess is bad: from far below Newton's method would overshoot
            // wildly, and from far above it would crawl. Neither the resistor nor
            // the diodes can carry more than all the current, so the answer is
            // just below the smaller of these, and a few steps reach it.
            isFromAbove = true;
            volts = std::min(
                current / conductance, diodeSlopeVolts * std::asinh(current / pairAmperes)
            );
            continue;
        }
        volts -= step;
        if (std::abs(step) < toleranceVolts) {
            break;
        }
    }
    return std::copysign(volts, amperes);
}

FeedbackDiodeClipper::FeedbackDiodeClipper(const FeedbackClipperParts& clipperParts) noexcept
    : parts(clipperParts) {}

void FeedbackDiodeClipper::prepare(double sampleRate) noexcept {
    capacitorConductance = parts.feedbackFarads * sampleRate;
    groundPath.prepare(
        sampleRate, 1.0 / (2.0 * std::numbers::pi * parts.groundOhms * parts.groundFarads)
    );
    reset();
}

void FeedbackDiodeClipper::reset() noexcept {
    groundPath.reset();
    diodeVolts = 0.0;
    previousDiodeVolts = 0.0;
}

double FeedbackDiodeClipper::process(double inputVolts) noexcept {
    // The op-amp keeps both of its inputs equal, so the input voltage drives the
    // ground path, and all of that current must pass through the feedback loop.
    const double current = groundPath.process(inputVolts) / parts.groundOhms;
    // Assuming that the voltage keeps moving at the same speed is a good guess.
    const double guess = 2.0 * diodeVolts - previousDiodeVolts;
    previousDiodeVolts = diodeVolts;
    diodeVolts = diodePairVolts(
        current + capacitorConductance * diodeVolts,
        feedbackConductance + capacitorConductance,
        guess
    );
    return inputVolts + diodeVolts;
}

} // namespace valtor::engine
