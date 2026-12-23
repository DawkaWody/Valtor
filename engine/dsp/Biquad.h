#pragma once

#include "engine/dsp/Denormals.h"

namespace valtor::engine {

/// Filter shapes from Robert Bristow-Johnson's Audio EQ Cookbook, normalised.
struct BiquadCoefficients {
    double b0 = 1.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double a1 = 0.0;
    double a2 = 0.0;

    [[nodiscard]] static BiquadCoefficients
    lowPass(double sampleRate, double frequency, double q) noexcept;
    [[nodiscard]] static BiquadCoefficients
    highPass(double sampleRate, double frequency, double q) noexcept;
    [[nodiscard]] static BiquadCoefficients
    peak(double sampleRate, double frequency, double q, double gainDb) noexcept;
    [[nodiscard]] static BiquadCoefficients
    lowShelf(double sampleRate, double frequency, double q, double gainDb) noexcept;
    [[nodiscard]] static BiquadCoefficients
    highShelf(double sampleRate, double frequency, double q, double gainDb) noexcept;

    /// The gain, as a factor, at one frequency.
    [[nodiscard]] double magnitudeAt(double sampleRate, double frequency) const noexcept;
};

/// A second-order filter for one channel.
class Biquad {
public:
    void setCoefficients(const BiquadCoefficients& newCoefficients) noexcept {
        coefficients = newCoefficients;
    }

    void reset() noexcept {
        state1 = 0.0;
        state2 = 0.0;
    }

    /// Call this about once per block, so that a fading sound ends in true silence.
    void removeDenormals() noexcept {
        state1 = withoutDenormals(state1);
        state2 = withoutDenormals(state2);
    }

    [[nodiscard]] double process(double input) noexcept {
        const double output = coefficients.b0 * input + state1;
        state1 = coefficients.b1 * input - coefficients.a1 * output + state2;
        state2 = coefficients.b2 * input - coefficients.a2 * output;
        return output;
    }

private:
    BiquadCoefficients coefficients;
    double state1 = 0.0;
    double state2 = 0.0;
};

} // namespace valtor::engine
