#include "engine/amp/ToneStack.h"

#include <algorithm>

namespace valtor::engine {

namespace {

/// What is left of a potentiometer at its end. Also avoids dividing by zero.
constexpr double residualOhms = 50.0;

using Vector = std::array<double, 3>;
using Matrix = std::array<Vector, 3>;

/// A voltage or current as a sum of the three capacitor voltages and the input.
struct Expression {
    Vector capacitors{};
    double input = 0.0;

    friend Expression operator+(const Expression& a, const Expression& b) noexcept {
        Expression sum{.capacitors = {}, .input = a.input + b.input};
        for (std::size_t i = 0; i < sum.capacitors.size(); ++i) {
            sum.capacitors[i] = a.capacitors[i] + b.capacitors[i];
        }
        return sum;
    }

    friend Expression operator*(double factor, const Expression& a) noexcept {
        return {
            .capacitors =
                {factor * a.capacitors[0], factor * a.capacitors[1], factor * a.capacitors[2]},
            .input = factor * a.input
        };
    }

    friend Expression operator-(const Expression& a, const Expression& b) noexcept {
        return a + -1.0 * b;
    }
};

Matrix inverse(const Matrix& m) noexcept {
    const auto cofactor = [&m](std::size_t row, std::size_t column) {
        const std::size_t row1 = (row + 1) % 3;
        const std::size_t row2 = (row + 2) % 3;
        const std::size_t column1 = (column + 1) % 3;
        const std::size_t column2 = (column + 2) % 3;
        return m[row1][column1] * m[row2][column2] - m[row1][column2] * m[row2][column1];
    };
    const double determinant =
        m[0][0] * cofactor(0, 0) + m[0][1] * cofactor(0, 1) + m[0][2] * cofactor(0, 2);
    Matrix result{};
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            result[row][column] = cofactor(column, row) / determinant;
        }
    }
    return result;
}

/// How fast each capacitor charges, and the output voltage.
struct NetworkEquations {
    std::array<Expression, 3> voltsPerSecond;
    Expression output;
};

/// Kirchhoff's laws for the network. The treble capacitor joins the input to the
/// top of the treble pot. The slope resistor joins the input to a node that feeds
/// the bass capacitor (to the top of the bass pot) and the mid capacitor (to the
/// wiper of the mid pot).
NetworkEquations
solveNetwork(const ToneStackParts& parts, double treble, double mid, double bass) noexcept {
    constexpr Expression input{.capacitors = {}, .input = 1.0};
    constexpr Expression trebleCapacitor{.capacitors = {1.0, 0.0, 0.0}};
    constexpr Expression bassCapacitor{.capacitors = {0.0, 1.0, 0.0}};
    constexpr Expression midCapacitor{.capacitors = {0.0, 0.0, 1.0}};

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
        .voltsPerSecond =
            {1.0 / parts.trebleFarads * trebleCurrent,
             1.0 / parts.bassFarads * bassCurrent,
             1.0 / parts.midFarads * (slopeCurrent - bassCurrent)},
        .output = bassTop + treble * parts.trebleOhms * trebleCurrent
    };
}

} // namespace

ToneStack::ToneStack(const ToneStackParts& stackParts) noexcept
    : parts(stackParts) {}

void ToneStack::prepare(double sampleRate) noexcept {
    halfStep = 0.5 / sampleRate;
    reset();
}

void ToneStack::reset() noexcept {
    capacitorVolts = {};
    previousInput = 0.0;
}

void ToneStack::setControls(double treble, double mid, double bass) noexcept {
    const auto network = solveNetwork(
        parts, std::clamp(treble, 0.0, 1.0), std::clamp(mid, 0.0, 1.0), std::clamp(bass, 0.0, 1.0)
    );

    // Trapezoidal rule, which is the bilinear transform in this form:
    // (1 - hA) next = (1 + hA) now + hB (input + previous input)
    Matrix implicitPart{};
    Matrix explicitPart{};
    for (std::size_t row = 0; row < numCapacitors; ++row) {
        for (std::size_t column = 0; column < numCapacitors; ++column) {
            const double identity = row == column ? 1.0 : 0.0;
            const double change = halfStep * network.voltsPerSecond[row].capacitors[column];
            implicitPart[row][column] = identity - change;
            explicitPart[row][column] = identity + change;
        }
    }
    const Matrix solution = inverse(implicitPart);
    transition = {};
    inputGains = {};
    for (std::size_t row = 0; row < numCapacitors; ++row) {
        for (std::size_t i = 0; i < numCapacitors; ++i) {
            inputGains[row] += solution[row][i] * halfStep * network.voltsPerSecond[i].input;
            for (std::size_t column = 0; column < numCapacitors; ++column) {
                transition[row][column] += solution[row][i] * explicitPart[i][column];
            }
        }
    }
    outputGains = network.output.capacitors;
    outputInputGain = network.output.input;
}

} // namespace valtor::engine
