#pragma once

namespace valtor::engine {

/// Changes a delay time by fading between two fixed times. Moving the time
/// itself would bend the pitch, and jumping would click.
///
/// The value can be anything a delay time is calculated from. A target set
/// during a fade is used for the next one.
class DelayTimeFade {
public:
    explicit DelayTimeFade(float initialValue) noexcept
        : previousValue(initialValue)
        , nextValue(initialValue)
        , target(initialValue) {}

    void prepare(double sampleRate) noexcept;

    /// Jumps to the target without a fade.
    void reset() noexcept;

    void setTarget(float newTarget) noexcept { target = newTarget; }

    /// Moves on by one sample. Returns true if a new fade has started, which
    /// changes previous() and next().
    [[nodiscard]] bool advance() noexcept {
        if (!isFading()) {
            return target != nextValue && startFade();
        }
        progress += step;
        return false;
    }

    [[nodiscard]] bool isFading() const noexcept { return progress < 1.0F; }

    [[nodiscard]] float previous() const noexcept { return previousValue; }

    [[nodiscard]] float next() const noexcept { return nextValue; }

    /// The share of the next value from 0 to 1. The previous one gets the rest.
    [[nodiscard]] float amount() const noexcept {
        return isFading() ? progress * progress * (3.0F - 2.0F * progress) : 1.0F;
    }

private:
    static constexpr double fadeSeconds = 0.03;

    [[nodiscard]] bool startFade() noexcept;

    float previousValue;
    float nextValue;
    float target;
    float progress = 1.0F;
    float step = 1.0F;
};

} // namespace valtor::engine
