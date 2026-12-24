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

/// A second-order filter for one channel. It remembers past sound and nothing that
/// depends on the coefficients (direct form 1), so they can change without a click.
class Biquad {
public:
    void setCoefficients(const BiquadCoefficients& newCoefficients) noexcept {
        coefficients = newCoefficients;
    }

    void reset() noexcept {
        input1 = 0.0;
        input2 = 0.0;
        output1 = 0.0;
        output2 = 0.0;
    }

    /// Call this about once per block, so that a fading sound ends in true silence.
    void removeDenormals() noexcept {
        output1 = withoutDenormals(output1);
        output2 = withoutDenormals(output2);
    }

    [[nodiscard]] double process(double input) noexcept {
        const double output = coefficients.b0 * input + coefficients.b1 * input1 +
                              coefficients.b2 * input2 - coefficients.a1 * output1 -
                              coefficients.a2 * output2;
        input2 = input1;
        input1 = input;
        output2 = output1;
        output1 = output;
        return output;
    }

private:
    BiquadCoefficients coefficients;
    // The last two samples that went in and came out.
    double input1 = 0.0;
    double input2 = 0.0;
    double output1 = 0.0;
    double output2 = 0.0;
};

} // namespace valtor::engine
