#pragma once

#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>

namespace valtor::tests {

/// The gain in decibels at one frequency of something with this impulse response.
[[nodiscard]] inline double
responseDb(std::span<const float> impulseResponse, double frequency, double sampleRate) {
    std::complex<double> sum;
    for (std::size_t i = 0; i < impulseResponse.size(); ++i) {
        const double angle =
            -2.0 * std::numbers::pi * frequency * static_cast<double>(i) / sampleRate;
        sum += static_cast<double>(impulseResponse[i]) * std::polar(1.0, angle);
    }
    return 20.0 * std::log10(std::abs(sum));
}

} // namespace valtor::tests
