#pragma once

namespace valtor::engine {

/// Moves to a new value in a straight line, so parameter changes do not click.
class SmoothedValue {
public:
    static constexpr double defaultRampSeconds = 0.02;

    explicit SmoothedValue(float initialValue, double rampTimeSeconds = defaultRampSeconds) noexcept
        : current(initialValue)
        , target(initialValue)
        , rampSeconds(rampTimeSeconds) {}

    void prepare(double sampleRate) noexcept;

    /// Jumps to the target without a ramp.
    void reset() noexcept;

    void setTarget(float newTarget) noexcept;

    /// Advances by one sample and returns the new value.
    [[nodiscard]] float next() noexcept;

    [[nodiscard]] float value() const noexcept { return current; }

    [[nodiscard]] bool isRamping() const noexcept { return samplesLeft > 0; }

private:
    float current;
    float target;
    double rampSeconds;
    float step = 0.0F;
    int rampLength = 1;
    int samplesLeft = 0;
};

} // namespace valtor::engine
