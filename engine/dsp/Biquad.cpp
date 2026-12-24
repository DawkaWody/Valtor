#include "engine/dsp/Biquad.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace valtor::engine {

namespace {

/// The values shared by all cookbook formulas.
struct Angle {
    double cosine;
    double alpha;
};

Angle angleFor(double sampleRate, double frequency, double q) noexcept {
    // Filters become unstable at half the sample rate.
    const double safeFrequency = std::clamp(frequency, 1.0, sampleRate * 0.49);
    const double omega = 2.0 * std::numbers::pi * safeFrequency / sampleRate;
    return {.cosine = std::cos(omega), .alpha = std::sin(omega) / (2.0 * q)};
}

BiquadCoefficients
normalised(double b0, double b1, double b2, double a0, double a1, double a2) noexcept {
    return {.b0 = b0 / a0, .b1 = b1 / a0, .b2 = b2 / a0, .a1 = a1 / a0, .a2 = a2 / a0};
}

} // namespace

BiquadCoefficients
BiquadCoefficients::lowPass(double sampleRate, double frequency, double q) noexcept {
    const auto [c, alpha] = angleFor(sampleRate, frequency, q);
    return normalised(
        (1.0 - c) / 2.0, 1.0 - c, (1.0 - c) / 2.0, 1.0 + alpha, -2.0 * c, 1.0 - alpha
    );
}

BiquadCoefficients
BiquadCoefficients::highPass(double sampleRate, double frequency, double q) noexcept {
    const auto [c, alpha] = angleFor(sampleRate, frequency, q);
    return normalised(
        (1.0 + c) / 2.0, -(1.0 + c), (1.0 + c) / 2.0, 1.0 + alpha, -2.0 * c, 1.0 - alpha
    );
}

BiquadCoefficients
BiquadCoefficients::peak(double sampleRate, double frequency, double q, double gainDb) noexcept {
    const auto [c, alpha] = angleFor(sampleRate, frequency, q);
    const double a = std::pow(10.0, gainDb / 40.0);
    return normalised(
        1.0 + alpha * a, -2.0 * c, 1.0 - alpha * a, 1.0 + alpha / a, -2.0 * c, 1.0 - alpha / a
    );
}

BiquadCoefficients BiquadCoefficients::lowShelf(
    double sampleRate, double frequency, double q, double gainDb
) noexcept {
    const auto [c, alpha] = angleFor(sampleRate, frequency, q);
    const double a = std::pow(10.0, gainDb / 40.0);
    const double slope = 2.0 * std::sqrt(a) * alpha;
    return normalised(
        a * ((a + 1.0) - (a - 1.0) * c + slope),
        2.0 * a * ((a - 1.0) - (a + 1.0) * c),
        a * ((a + 1.0) - (a - 1.0) * c - slope),
        (a + 1.0) + (a - 1.0) * c + slope,
        -2.0 * ((a - 1.0) + (a + 1.0) * c),
        (a + 1.0) + (a - 1.0) * c - slope
    );
}

BiquadCoefficients BiquadCoefficients::highShelf(
    double sampleRate, double frequency, double q, double gainDb
) noexcept {
    const auto [c, alpha] = angleFor(sampleRate, frequency, q);
    const double a = std::pow(10.0, gainDb / 40.0);
    const double slope = 2.0 * std::sqrt(a) * alpha;
    return normalised(
        a * ((a + 1.0) + (a - 1.0) * c + slope),
        -2.0 * a * ((a - 1.0) + (a + 1.0) * c),
        a * ((a + 1.0) + (a - 1.0) * c - slope),
        (a + 1.0) - (a - 1.0) * c + slope,
        2.0 * ((a - 1.0) - (a + 1.0) * c),
        (a + 1.0) - (a - 1.0) * c - slope
    );
}

double BiquadCoefficients::magnitudeAt(double sampleRate, double frequency) const noexcept {
    const auto z = std::polar(1.0, -2.0 * std::numbers::pi * frequency / sampleRate);
    return std::abs((b0 + b1 * z + b2 * z * z) / (1.0 + a1 * z + a2 * z * z));
}

} // namespace valtor::engine
