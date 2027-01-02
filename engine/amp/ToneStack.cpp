#include "engine/amp/ToneStack.h"

#include <algorithm>

namespace valtor::engine {

namespace {

/// What is left of a potentiometer at its end. Also avoids dividing by zero.
constexpr double residualOhms = 50.0;

using Expression = NetworkExpression<3>;

/// Kirchhoff's laws for the network. The treble capacitor joins the input to the
/// top of the treble pot. The slope resistor joins the input to a node that feeds
/// the bass capacitor (to the top of the bass pot) and the mid capacitor (to the
/// wiper of the mid pot).
NetworkEquations<3>
solveNetwork(const ToneStackParts& parts, double treble, double mid, double bass) noexcept {
    constexpr Expression input = networkInput<3>;
    constexpr Expression trebleCapacitor = networkMemory<3>(0);
    constexpr Expression bassCapacitor = networkMemory<3>(1);
    constexpr Expression midCapacitor = networkMemory<3>(2);

    const double midToGround = mid * parts.midOhms + residualOhms;
    const double bassToMid = bass * parts.bassOhms + (1.0 - mid) * parts.midOhms + residualOhms;
    const double sourceConductance = 1.0 / parts.trebleOhms + 1.0 / parts.slopeOhms;

    const Expression slopeNode =
        1.0 / (1.0 + midToGround * sourceConductance) *
        (midToGround * (sourceConductance * input +
                        1.0 / parts.trebleOhms * (bassCapacitor - trebleCapacitor)) +
         midCapacitor);
    const Expression bassTop = slopeNode - bassCapacitor;
    const Expression trebleCurrent = 1.0 / parts.trebleOhms * (input - trebleCapacitor - bassTop);
    const Expression slopeCurrent = 1.0 / parts.slopeOhms * (input - slopeNode);
    const Expression bassPotCurrent = 1.0 / bassToMid * (midCapacitor - bassCapacitor);
    const Expression bassCurrent = bassPotCurrent - trebleCurrent;

    return {
        .changePerSecond =
            {1.0 / parts.trebleFarads * trebleCurrent,
             1.0 / parts.bassFarads * bassCurrent,
             1.0 / parts.midFarads * (slopeCurrent - bassCurrent)},
        .output = bassTop + treble * parts.trebleOhms * trebleCurrent
    };
}

} // namespace

ToneStack::ToneStack(const ToneStackParts& stackParts) noexcept
    : parts(stackParts) {}

void ToneStack::setControls(double treble, double mid, double bass) noexcept {
    network.setEquations(solveNetwork(
        parts, std::clamp(treble, 0.0, 1.0), std::clamp(mid, 0.0, 1.0), std::clamp(bass, 0.0, 1.0)
    ));
}

} // namespace valtor::engine
