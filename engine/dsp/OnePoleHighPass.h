#pragma once

#include <cmath>
#include <numbers>

namespace valtor::engine {

/// Removes DC and very low frequencies from one channel, like a coupling capacitor.
class OnePoleHighPass {
public:
    void prepare(double sampleRate, double frequency) noexcept {
        const double warped = std::tan(std::numbers::pi * frequency / sampleRate);
        coefficient = warped / (1.0 + warped);
        reset();
    }

    void reset() noexcept { state = 0.0; }

    [[nodiscard]] double process(double input) noexcept {
        const double change = (input - state) * coefficient;
        const double low = state + change;
        state = low + change;
        return input - low;
    }

private:
    double coefficient = 0.0;
    double state = 0.0;
};

} // namespace valtor::engine
