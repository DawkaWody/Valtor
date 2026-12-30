#include "engine/dsp/TransistorPairFuzz.h"

#include "engine/dsp/OnePoleLowPass.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace valtor::engine {

namespace {

constexpr double supplyVolts = 9.0;
constexpr double firstCollectorOhms = 33e3;
/// The original has 8.67 kOhm. Players often trim it until the collector rests near
/// half the supply. With these transistors, that takes this value.
constexpr double secondCollectorOhms = 12e3;
constexpr double feedbackOhms = 100e3;
constexpr double fuzzPotOhms = 1e3;
constexpr double inputFarads = 2.2e-6;
constexpr double bypassFarads = 20e-6;

// Our estimates. The audio interface has measured the guitar without load, so the
// pickup that the low input resistance would load is added here. It dulls the sound.
/// A pickup alone has about 7 kOhm. The rest stands for the pots of the guitar, and
/// lets the sound clean up as early as players expect.
constexpr double pickupOhms = 25e3;
constexpr double pickupHenries = 2.0;
/// Between base and collector of each transistor.
constexpr double junctionFarads = 30e-12;

constexpr double saturationAmperes = 2.029e-6;
/// Share of the collector current that enters at the base, forwards and backwards.
constexpr double baseShare = 1.0 / 108.1;
constexpr double reverseShare = 1.0 / 8.602;
constexpr double thermalVolts = 0.0255;
constexpr double forwardSlopeVolts = 1.062 * thermalVolts;
constexpr double reverseSlopeVolts = 1.105 * thermalVolts;

enum Node : std::size_t { firstBase, firstCollector, secondEmitter, secondCollector };

/// Current through a junction and how fast it rises with the voltage.
struct Junction {
    double amperes;
    double conductance;
};

/// Dividing is slow, so this takes the inverse of the slope.
Junction junctionAt(double volts, double perVolt) noexcept {
    // Beyond any voltage of the solved circuit. Only keeps bad guesses finite.
    constexpr double largestExponent = 40.0;
    const double growth = saturationAmperes * std::exp(std::min(volts * perVolt, largestExponent));
    return {.amperes = growth - saturationAmperes, .conductance = growth * perVolt};
}

/// Currents into base and collector, with their slopes.
struct Transistor {
    Transistor(double baseEmitterVolts, double baseCollectorVolts) noexcept
        : forward(junctionAt(baseEmitterVolts, 1.0 / forwardSlopeVolts))
        , reverse(junctionAt(baseCollectorVolts, 1.0 / reverseSlopeVolts))
        , baseAmperes(forward.amperes * baseShare + reverse.amperes * reverseShare)
        , collectorAmperes(forward.amperes - reverse.amperes * (1.0 + reverseShare)) {}

    Junction forward;
    Junction reverse;
    double baseAmperes;
    double collectorAmperes;
};

/// The largest share of a step that keeps a junction from jumping far up its
/// exponential curve, where Newton's method would need many steps to come back.
double safeShare(double volts, double change, double slopeVolts) noexcept {
    constexpr double largestRise = 3.0;
    const double conducting = 4.0 * slopeVolts;
    const double limit = std::max(conducting - volts, 0.0) + largestRise * slopeVolts;
    return change > limit ? limit / change : 1.0;
}

} // namespace

TransistorPairFuzz::TransistorPairFuzz() noexcept {
    // Without sound, coil and capacitors carry no current.
    constexpr int plenty = 500;
    idleNodes = {0.1, 0.5, 0.3, 5.0};
    static_cast<void>(solve(idleNodes, {}, plenty));
    // From so close, one more step reaches the limits of the number format.
    static_cast<void>(solve(idleNodes, {}, plenty));
}

void TransistorPairFuzz::prepare(double sampleRate) noexcept {
    rate = sampleRate;
    coilOhms = pickupHenries * matchedStepsPerSecond(sampleRate);
    inputVoltsPerAmpere = 1.0 / (2.0 * inputFarads * sampleRate);
    surroundings.sourceConductance = 1.0 / (pickupOhms + coilOhms + inputVoltsPerAmpere);
    surroundings.junctionConductance = junctionFarads * sampleRate;
    reset();
}

void TransistorPairFuzz::reset() noexcept {
    nodes = idleNodes;
    previousNodes = idleNodes;
    sourceAmperes = 0.0;
    coilVolts = 0.0;
    inputCapacitorVolts = -idleNodes[firstBase];
    // No current flows into the first base from the guitar, so the capacitor holds
    // back the whole base voltage.
    bypassVolts = idleNodes[secondEmitter];
    surroundings.junctionVolts = {
        nodes[firstBase] - nodes[firstCollector], nodes[firstCollector] - nodes[secondCollector]
    };
}

void TransistorPairFuzz::setFuzz(double position) noexcept {
    // The capacitor goes from the wiper to ground. Seen from the emitter, the same
    // happens with the whole pot beside a resistor and a smaller capacitor in series.
    // In that form the capacitor always rests at the emitter's voltage, so turning
    // the knob doesn't thump.
    const double open = std::max(position, 1e-3);
    const double seriesOhms = fuzzPotOhms * (1.0 - open) / open;
    bypassVoltsPerAmpere = 1.0 / (bypassFarads * open * open * rate);
    surroundings.bypassConductance = 1.0 / (seriesOhms + bypassVoltsPerAmpere);
}

bool TransistorPairFuzz::solve(
    Nodes& nodes, const Surroundings& around, int maximumIterations
) noexcept {
    constexpr double toleranceVolts = 1e-4;
    constexpr double feedbackConductance = 1.0 / feedbackOhms;
    constexpr double fuzzPotConductance = 1.0 / fuzzPotOhms;
    constexpr double firstCollectorConductance = 1.0 / firstCollectorOhms;
    constexpr double secondCollectorConductance = 1.0 / secondCollectorOhms;

    for (int iteration = 0; iteration < maximumIterations; ++iteration) {
        const double base1 = nodes[firstBase];
        const double collector1 = nodes[firstCollector];
        const double emitter2 = nodes[secondEmitter];
        const double collector2 = nodes[secondCollector];
        const Transistor first{base1, base1 - collector1};
        const Transistor second{collector1 - emitter2, collector1 - collector2};

        const double junction = around.junctionConductance;
        const double junction1Amperes = junction * (base1 - collector1 - around.junctionVolts[0]);
        const double junction2Amperes =
            junction * (collector1 - collector2 - around.junctionVolts[1]);
        const double feedbackAmperes = (emitter2 - base1) * feedbackConductance;

        // Currents that flow out of each node. All must become zero.
        const Nodes excess{
            first.baseAmperes + around.sourceConductance * base1 - around.sourceAmperes -
                feedbackAmperes + junction1Amperes,
            first.collectorAmperes + second.baseAmperes +
                (collector1 - supplyVolts) * firstCollectorConductance - junction1Amperes +
                junction2Amperes,
            emitter2 * fuzzPotConductance + around.bypassConductance * emitter2 -
                around.bypassAmperes + feedbackAmperes - second.baseAmperes -
                second.collectorAmperes,
            second.collectorAmperes + (collector2 - supplyVolts) * secondCollectorConductance -
                junction2Amperes,
        };

        // How these currents change with the voltages.
        const double forward1 = first.forward.conductance;
        const double reverse1 = first.reverse.conductance;
        const double forward2 = second.forward.conductance;
        const double reverse2 = second.reverse.conductance;
        const double a01 = -reverse1 * reverseShare - junction;
        const double a00 =
            forward1 * baseShare + around.sourceConductance + feedbackConductance - a01;
        const double a02 = -feedbackConductance;
        const double a10 = forward1 - reverse1 * (1.0 + reverseShare) - junction;
        const double a12 = -forward2 * baseShare;
        const double a13 = -reverse2 * reverseShare - junction;
        const double a11 = reverse1 * (1.0 + reverseShare) + firstCollectorConductance +
                           2.0 * junction + forward2 * baseShare + reverse2 * reverseShare;
        const double a20 = -feedbackConductance;
        const double a21 = -forward2 * (1.0 + baseShare) + reverse2;
        const double a22 = fuzzPotConductance + around.bypassConductance + feedbackConductance +
                           forward2 * (1.0 + baseShare);
        const double a23 = -reverse2;
        const double a31 = forward2 - reverse2 * (1.0 + reverseShare) - junction;
        const double a32 = -forward2;
        const double a33 = reverse2 * (1.0 + reverseShare) + secondCollectorConductance + junction;

        // Gaussian elimination. The last collector and the first base each touch few
        // others, so two equations for the middle remain.
        const double from3To1 = a13 / a33;
        const double from3To2 = a23 / a33;
        const double from0To1 = a10 / a00;
        const double from0To2 = a20 / a00;
        const double m11 = a11 - from3To1 * a31 - from0To1 * a01;
        const double m12 = a12 - from3To1 * a32 - from0To1 * a02;
        const double m21 = a21 - from3To2 * a31 - from0To2 * a01;
        const double m22 = a22 - from3To2 * a32 - from0To2 * a02;
        const double r1 = -excess[1] + from3To1 * excess[3] + from0To1 * excess[0];
        const double r2 = -excess[2] + from3To2 * excess[3] + from0To2 * excess[0];
        const double determinant = m11 * m22 - m12 * m21;
        const double step1 = (r1 * m22 - r2 * m12) / determinant;
        const double step2 = (r2 * m11 - r1 * m21) / determinant;
        const double step0 = (-excess[0] - a01 * step1 - a02 * step2) / a00;
        const double step3 = (-excess[3] - a31 * step1 - a32 * step2) / a33;

        const double share = std::min(
            {safeShare(base1, step0, forwardSlopeVolts),
             safeShare(base1 - collector1, step0 - step1, reverseSlopeVolts),
             safeShare(collector1 - emitter2, step1 - step2, forwardSlopeVolts),
             safeShare(collector1 - collector2, step1 - step3, reverseSlopeVolts)}
        );
        nodes[firstBase] += share * step0;
        nodes[firstCollector] += share * step1;
        nodes[secondEmitter] += share * step2;
        nodes[secondCollector] += share * step3;
        const double largest =
            std::max({std::abs(step0), std::abs(step1), std::abs(step2), std::abs(step3)});
        if (largest < toleranceVolts) {
            return true;
        }
    }
    return false;
}

double TransistorPairFuzz::process(double guitarVolts) noexcept {
    // Coil and input capacitor use the trapezoidal rule, which keeps the treble the
    // same at every sample rate.
    const double sourceVolts = guitarVolts + coilOhms * sourceAmperes + coilVolts -
                               inputCapacitorVolts - inputVoltsPerAmpere * sourceAmperes;
    surroundings.sourceAmperes = surroundings.sourceConductance * sourceVolts;
    surroundings.bypassAmperes = surroundings.bypassConductance * bypassVolts;

    // Two or three steps are enough almost always, since the voltages move little
    // from one sample to the next.
    constexpr int maximumIterations = 20;
    constexpr double largestGuessedChange = 0.5 * forwardSlopeVolts;
    const Nodes before = nodes;
    for (std::size_t i = 0; i < numNodes; ++i) {
        // Assuming that the voltages keep moving at the same speed is a good guess,
        // unless they move so fast that they are about to stop.
        const double change = nodes[i] - previousNodes[i];
        if (std::abs(change) < largestGuessedChange) {
            nodes[i] += change;
        }
    }
    previousNodes = before;
    static_cast<void>(solve(nodes, surroundings, maximumIterations));

    const double amperes = surroundings.sourceConductance * (sourceVolts - nodes[firstBase]);
    coilVolts = coilOhms * (amperes - sourceAmperes) - coilVolts;
    inputCapacitorVolts += inputVoltsPerAmpere * (amperes + sourceAmperes);
    sourceAmperes = amperes;
    bypassVolts += bypassVoltsPerAmpere * surroundings.bypassConductance *
                   (nodes[secondEmitter] - bypassVolts);
    surroundings.junctionVolts = {
        nodes[firstBase] - nodes[firstCollector], nodes[firstCollector] - nodes[secondCollector]
    };

    // Rounding keeps the voltages from ever resting exactly. This is far below any
    // sound, and other units recognise silence by true zeros.
    constexpr double silentVolts = 1e-9;
    const double output = nodes[secondCollector] - idleNodes[secondCollector];
    return std::abs(output) < silentVolts ? 0.0 : output;
}

} // namespace valtor::engine
