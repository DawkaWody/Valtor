#pragma once

#include <cmath>
#include <numbers>

namespace valtor::engine {

/// How strongly a coil or capacitor resists a change from one sample to the next.
/// Twice the sample rate would be exact in the lows but too dull in the highs. This
/// is exact at 10 kHz, so that the treble hardly depends on the sample rate.
[[nodiscard]] inline double matchedStepsPerSecond(double sampleRate) noexcept {
    constexpr double exactAngularFrequency = 2.0 * std::numbers::pi * 10000.0;
    return exactAngularFrequency / std::tan(exactAngularFrequency / (2.0 * sampleRate));
}

/// A resistor followed by a capacitor to ground, for one channel. Both may change
/// while playing.
class OnePoleLowPass {
public:
    void prepare(double sampleRate) noexcept {
        stepsPerSecond = matchedStepsPerSecond(sampleRate);
        reset();
    }

    /// For a filter that is known by its corner frequency and stays fixed.
    void prepare(double sampleRate, double frequency) noexcept {
        prepare(sampleRate);
        const double warped = std::tan(std::numbers::pi * frequency / sampleRate);
        coefficient = warped / (1.0 + warped);
    }

    /// Resistance times capacitance. Call prepare() first.
    void setTimeConstant(double seconds) noexcept {
        coefficient = 1.0 / (1.0 + stepsPerSecond * seconds);
    }

    void reset() noexcept { state = 0.0; }

    [[nodiscard]] double process(double input) noexcept {
        const double change = (input - state) * coefficient;
        const double output = state + change;
        state = output + change;
        return output;
    }

private:
    double stepsPerSecond = 0.0;
    double coefficient = 1.0;
    double state = 0.0;
};

} // namespace valtor::engine
