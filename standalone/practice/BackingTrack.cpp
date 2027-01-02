#include "standalone/practice/BackingTrack.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace valtor::standalone {

namespace {

/// Damaged files can hold anything, and files with decimals can exceed 1.
float usable(float sample) {
    constexpr float highest = 4.0F;
    return std::isfinite(sample) ? std::clamp(sample, -highest, highest) : 0.0F;
}

} // namespace

BackingTrack::BackingTrack(int framesPerSecond, std::int64_t expectedLength)
    : rate(framesPerSecond)
    , expected(std::clamp(expectedLength, std::int64_t{0}, maximumFrames))
    , blocks(static_cast<std::size_t>(maximumFrames / blockLength)) {}

bool BackingTrack::append(std::span<const float> left, std::span<const float> right) {
    assert(left.size() == right.size());
    const std::int64_t start = ready.load(std::memory_order_relaxed);
    const std::int64_t end = start + std::ssize(left);
    if (end > maximumFrames) {
        return false;
    }
    for (std::int64_t i = start; i < end; ++i) {
        auto& block = blocks[static_cast<std::size_t>(i / blockLength)];
        if (block == nullptr) {
            block = std::make_unique<Block>();
        }
        const auto source = static_cast<std::size_t>(i - start);
        (*block)[static_cast<std::size_t>(i % blockLength)] = {
            usable(left[source]), usable(right[source])
        };
    }
    ready.store(end, std::memory_order_release);
    return true;
}

void BackingTrack::finish() noexcept {
    finished.store(true, std::memory_order_release);
}

BackingTrack::Frame BackingTrack::frame(std::int64_t index) const noexcept {
    if (index < 0 || index >= numReady()) {
        return {};
    }
    const auto& block = *blocks[static_cast<std::size_t>(index / blockLength)];
    return block[static_cast<std::size_t>(index % blockLength)];
}

} // namespace valtor::standalone
