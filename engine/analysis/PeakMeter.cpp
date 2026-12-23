#include "engine/analysis/PeakMeter.h"

#include <algorithm>
#include <cmath>

namespace valtor::engine {

void PeakMeter::push(std::span<const float> samples) noexcept {
    float blockPeak = 0.0F;
    for (const float sample : samples) {
        blockPeak = std::max(blockPeak, std::abs(sample));
    }

    float previous = peak.load(std::memory_order_relaxed);
    while (blockPeak > previous &&
           !peak.compare_exchange_weak(previous, blockPeak, std::memory_order_relaxed)) {
    }
}

float PeakMeter::takePeak() noexcept {
    return peak.exchange(0.0F, std::memory_order_relaxed);
}

} // namespace valtor::engine
