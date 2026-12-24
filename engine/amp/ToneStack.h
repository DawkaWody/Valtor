#pragma once

#include <array>
#include <cstddef>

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
/// same circuit with the capacitor voltages as its memory. Those stay valid when
/// a resistance changes. The frequency response is identical.
class ToneStack {
public:
    explicit ToneStack(const ToneStackParts& stackParts) noexcept;

    /// Call setControls afterwards.
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// Electrical positions of the three potentiometers, 0 to 1.
    void setControls(double treble, double mid, double bass) noexcept;

    [[nodiscard]] double process(double input) noexcept {
        const double inputSum = input + previousInput;
        previousInput = input;
        Vector next{};
        for (std::size_t row = 0; row < numCapacitors; ++row) {
            next[row] = inputGains[row] * inputSum;
            for (std::size_t column = 0; column < numCapacitors; ++column) {
                next[row] += transition[row][column] * capacitorVolts[column];
            }
        }
        capacitorVolts = next;
        return outputInputGain * input + outputGains[0] * next[0] + outputGains[1] * next[1] +
               outputGains[2] * next[2];
    }

private:
    static constexpr std::size_t numCapacitors = 3;
    using Vector = std::array<double, numCapacitors>;
    using Matrix = std::array<Vector, numCapacitors>;

    ToneStackParts parts;
    double halfStep = 0.0;

    Matrix transition{};
    Vector inputGains{};
    Vector outputGains{};
    double outputInputGain = 0.0;

    Vector capacitorVolts{};
    double previousInput = 0.0;
};

} // namespace valtor::engine
