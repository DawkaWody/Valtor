#pragma once

#include <atomic>
#include <span>

namespace valtor::engine {

/// Carries the highest level from the audio thread to the interface.
class PeakMeter {
public:
    /// Audio thread: includes these samples in the current peak.
    void push(std::span<const float> samples) noexcept;

    /// Interface thread: returns the peak since the last call and starts over.
    [[nodiscard]] float takePeak() noexcept;

private:
    static_assert(std::atomic<float>::is_always_lock_free);
    std::atomic<float> peak{0.0F};
};

} // namespace valtor::engine
