#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace valtor::engine {

/// Lets the interface look at the most recent sound, for a tuner or a spectrum.
///
/// One thread writes and never waits. Any other thread may copy.
class SampleTap {
public:
    /// The most samples that can be copied at once: 170 ms at 96 kHz.
    static constexpr std::size_t maximumCopyLength = 16384;

    SampleTap();

    /// Audio thread: adds new samples.
    void push(std::span<const float> samples) noexcept;

    /// Interface thread: fills the whole destination with the newest samples,
    /// oldest first. Positions from before the first push are silent. Returns
    /// false if the samples were overwritten during the copy, which only happens
    /// if this thread was paused for long. The destination is then unusable.
    [[nodiscard]] bool copyLatest(std::span<float> destination) const noexcept;

private:
    /// Room for new samples while older ones are being copied.
    static constexpr std::size_t capacity = 2 * maximumCopyLength;
    static_assert(std::atomic<float>::is_always_lock_free);
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

    std::vector<std::atomic<float>> buffer;
    // Both count all samples since the start. They differ during push().
    std::atomic<std::uint64_t> startedPosition{0};
    std::atomic<std::uint64_t> finishedPosition{0};
};

} // namespace valtor::engine
