#pragma once

namespace valtor::engine {

/// Moves to a new value in a straight line, so parameter changes do not click.
class SmoothedValue {
public:
    explicit SmoothedValue(float initialValue) noexcept
        : current(initialValue)
        , target(initialValue) {}

    void prepare(double sampleRate) noexcept;

    /// Jumps to the target without a ramp.
    void reset() noexcept;

    void setTarget(float newTarget) noexcept;

    /// Advances by one sample and returns the new value.
    [[nodiscard]] float next() noexcept;

private:
    static constexpr double rampSeconds = 0.02;

    float current;
    float target;
    float step = 0.0F;
    int rampLength = 1;
    int samplesLeft = 0;
};

} // namespace valtor::engine
