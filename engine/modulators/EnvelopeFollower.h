#pragma once

#include <span>

namespace valtor::engine {

/// Follows how hard the guitar is played.
class EnvelopeFollower {
public:
    /// Attack and release are the times in which it gets about two thirds of the
    /// way to a louder or quieter sound.
    void setTimes(double sampleRate, float attackMs, float releaseMs) noexcept;

    void listen(std::span<const float> guitar) noexcept;

    void reset() noexcept { level = 0.0F; }

    /// The level as a gain. It is never below zero and always finite.
    [[nodiscard]] float value() const noexcept { return level; }

private:
    float attackShare = 1.0F;
    float releaseShare = 1.0F;
    float level = 0.0F;
};

} // namespace valtor::engine
