#include "engine/amp/ShelvingToneStack.h"

#include <algorithm>

namespace valtor::engine {

namespace {

/// What is left of a potentiometer at its end. Also avoids dividing by zero.
constexpr double residualOhms = 50.0;

// Each lower part has a tenth of the impedance of the upper one, so with both pots at a
// tenth the circuit passes the same share of all frequencies. The values are ours.
constexpr double bassTopOhms = 100e3;
constexpr double bassBottomOhms = 10e3;
constexpr double bassPotOhms = 1e6;
constexpr double bassTopFarads = 2.2e-9;
constexpr double bassBottomFarads = 20e-9;
constexpr double joiningOhms = 100e3;
constexpr double trebleTopFarads = 560e-12;
constexpr double trebleBottomFarads = 5.6e-9;
constexpr double treblePotOhms = 500e3;

// A dip around 550 Hz.
constexpr double dipSourceOhms = 33e3;
constexpr double dipPotOhms = 100e3;
constexpr double dipResidualOhms = 6.8e3;
constexpr double dipHenries = 4.0;
constexpr double dipFarads = 20e-9;

/// Kirchhoff's laws. Bass: a resistor from the input, the pot with a capacitor beside each
/// half, and a resistor to ground. Treble: a capacitor from the input, the pot, and a
/// capacitor to ground. The wiper of the treble pot is the output, and a resistor joins
/// the wiper of the bass pot to it.
NetworkEquations<4> solveShelves(double treble, double bass) noexcept {
    using Expression = NetworkExpression<4>;
    constexpr Expression input = networkInput<4>;
    constexpr Expression bassTop = networkMemory<4>(0);
    constexpr Expression bassBottom = networkMemory<4>(1);
    constexpr Expression trebleTop = networkMemory<4>(2);
    constexpr Expression trebleBottom = networkMemory<4>(3);

    const double bassAbove = (1.0 - bass) * bassPotOhms + residualOhms;
    const double bassBelow = bass * bassPotOhms + residualOhms;
    const double trebleAbove = (1.0 - treble) * treblePotOhms + residualOhms;
    const double trebleBelow = treble * treblePotOhms + residualOhms;
    constexpr double seriesOhms = bassTopOhms + bassBottomOhms;
    constexpr double wiperOhms = joiningOhms + bassTopOhms * bassBottomOhms / seriesOhms;

    // The bass wiper without the current that leaves through the joining resistor.
    const Expression unloadedWiper =
        bassBottom + bassBottomOhms / seriesOhms * (input - bassTop - bassBottom);
    const Expression output =
        1.0 / (1.0 / wiperOhms + 1.0 / trebleAbove + 1.0 / trebleBelow) *
        (1.0 / wiperOhms * unloadedWiper + 1.0 / trebleAbove * (input - trebleTop) +
         1.0 / trebleBelow * trebleBottom);
    const Expression joiningCurrent = 1.0 / wiperOhms * (unloadedWiper - output);
    const Expression topCurrent =
        1.0 / seriesOhms * (input - bassTop - bassBottom + bassBottomOhms * joiningCurrent);

    return {
        .changePerSecond =
            {1.0 / bassTopFarads * (topCurrent - 1.0 / bassAbove * bassTop),
             1.0 / bassBottomFarads * (topCurrent - joiningCurrent - 1.0 / bassBelow * bassBottom),
             1.0 / (trebleTopFarads * trebleAbove) * (input - trebleTop - output),
             1.0 / (trebleBottomFarads * trebleBelow) * (output - trebleBottom)},
        .output = output
    };
}

/// A resistor from the input to the output, and from there the pot, the coil and the
/// capacitor to ground. Remembers the current of the coil and the capacitor's voltage.
NetworkEquations<2> solveDip(double mid) noexcept {
    using Expression = NetworkExpression<2>;
    constexpr Expression input = networkInput<2>;
    constexpr Expression current = networkMemory<2>(0);
    constexpr Expression capacitor = networkMemory<2>(1);

    const double branchOhms = mid * dipPotOhms + dipResidualOhms;
    const Expression output = input - dipSourceOhms * current;
    return {
        .changePerSecond =
            {1.0 / dipHenries * (output - branchOhms * current - capacitor),
             1.0 / dipFarads * current},
        .output = output
    };
}

} // namespace

void ShelvingToneStack::prepare(double sampleRate) noexcept {
    shelves.prepare(sampleRate);
    dip.prepare(sampleRate);
}

void ShelvingToneStack::reset() noexcept {
    shelves.reset();
    dip.reset();
}

void ShelvingToneStack::setControls(double treble, double mid, double bass) noexcept {
    shelves.setEquations(solveShelves(std::clamp(treble, 0.0, 1.0), std::clamp(bass, 0.0, 1.0)));
    dip.setEquations(solveDip(std::clamp(mid, 0.0, 1.0)));
}

} // namespace valtor::engine
