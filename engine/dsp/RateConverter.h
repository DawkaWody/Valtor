#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace valtor::engine {

/// Converts one channel to another sample rate without changing its timing: each
/// output sample is the input at exactly that moment, minus the delay asked for.
///
/// Leaves sound up to 20 kHz unchanged and reduces everything that would alias
/// onto it by 80 dB. The exception is a rate below 44.1 kHz, which can't hold so
/// much and limits the range to 90% of what it can hold.
class RateConverter {
public:
    /// May allocate. The backlog is the most input samples that will wait
    /// between push() and next().
    void prepare(int newInputRate, int newOutputRate, int maximumBacklog);

    /// Input samples that must follow a moment before it can be calculated.
    [[nodiscard]] int lookAhead() const noexcept { return halfWidth; }

    /// Starts with silence. The delay is in output samples.
    void reset(int delay) noexcept;

    void push(float sample) noexcept;
    [[nodiscard]] bool hasOutput() const noexcept;

    /// Calculates the next output sample. Only allowed if there is one.
    [[nodiscard]] float next() noexcept;

private:
    [[nodiscard]] std::span<const float> kernel(int phase) const noexcept;

    int inputRate = 1;
    int outputRate = 1;
    int halfWidth = 0;
    /// Weights of the input samples around a moment, for evenly spaced moments
    /// between two samples. Those between are interpolated.
    std::vector<float> kernels;

    /// Written twice, so that the latest samples are always in one piece.
    std::vector<float> history;
    std::int64_t numPushed = 0;
    /// The next output's position in the input: whole samples, and a fraction in
    /// units of 1 / outputRate. Whole numbers can't drift.
    std::int64_t position = 0;
    std::int64_t fraction = 0;
};

} // namespace valtor::engine
