#pragma once

#include <cmath>
#include <numbers>

namespace valtor::engine {

/// Turns down high frequencies of one channel gently, by 6 dB for each octave, like
/// a resistor followed by a capacitor to ground.
class OnePoleLowPass {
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
        return low;
    }

private:
    double coefficient = 0.0;
    double state = 0.0;
};

} // namespace valtor::engine
