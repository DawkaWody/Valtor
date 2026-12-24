#include "engine/analysis/SampleTap.h"

#include <algorithm>
#include <cassert>

namespace valtor::engine {

SampleTap::SampleTap()
    : buffer(capacity) {}

void SampleTap::push(std::span<const float> samples) noexcept {
    const auto position = finishedPosition.load(std::memory_order_relaxed);
    const auto end = position + samples.size();
    startedPosition.store(end, std::memory_order_relaxed);
    // A reader that sees any sample written below also sees the new start.
    std::atomic_thread_fence(std::memory_order_release);

    const auto newest = samples.last(std::min(samples.size(), capacity));
    const auto first = end - newest.size();
    for (std::size_t i = 0; i < newest.size(); ++i) {
        buffer[(first + i) % capacity].store(newest[i], std::memory_order_relaxed);
    }
    finishedPosition.store(end, std::memory_order_release);
}

bool SampleTap::copyLatest(std::span<float> destination) const noexcept {
    assert(destination.size() <= maximumCopyLength);
    const auto end = finishedPosition.load(std::memory_order_acquire);
    // Adding the capacity keeps the position positive just after the start.
    const auto first = end + capacity - destination.size();
    for (std::size_t i = 0; i < destination.size(); ++i) {
        destination[i] = buffer[(first + i) % capacity].load(std::memory_order_relaxed);
    }

    std::atomic_thread_fence(std::memory_order_acquire);
    const auto started = startedPosition.load(std::memory_order_relaxed);
    return started - end <= capacity - destination.size();
}

} // namespace valtor::engine
