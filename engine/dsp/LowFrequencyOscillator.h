#pragma once

#include <cmath>

namespace valtor::engine {

/// The slow movement behind chorus, phaser and tremolo. It counts the position
/// within a cycle, sample by sample, so it runs equally fast at every sample rate
/// and block size. A new rate changes the speed but never jumps.
class LowFrequencyOscillator {
public:
    void prepare(double newSampleRate) noexcept {
        sampleRate = newSampleRate;
        reset();
    }

    /// Starts a new cycle.
    void reset() noexcept { phase = 0.0; }

    void setRate(float hertz) noexcept { rate = hertz; }

    /// Advances by one sample and returns the position in the cycle, from 0 to 1.
    [[nodiscard]] double next() noexcept {
        phase += rate / sampleRate;
        phase -= std::floor(phase);
        return phase;
    }

private:
    double sampleRate = 48000.0;
    double rate = 1.0;
    double phase = 0.0;
};

/// A triangle wave from -1 to 1 that starts at 0 and rises. Any position counts,
/// also beyond one cycle.
[[nodiscard]] inline double triangleWave(double phase) noexcept {
    const double shifted = phase + 0.25;
    return 1.0 - 4.0 * std::abs(shifted - std::floor(shifted) - 0.5);
}

/// Bends the corners of a triangle wave. A roundness of 0 changes nothing, and 1
/// gives nearly a sine wave.
[[nodiscard]] constexpr double roundedTriangle(double triangle, double roundness) noexcept {
    return triangle * (1.0 + 0.5 * roundness * (1.0 - triangle * triangle));
}

} // namespace valtor::engine
