#include "engine/dsp/SmoothedValue.h"

#include <algorithm>

namespace valtor::engine {

void SmoothedValue::prepare(double sampleRate) noexcept {
    rampLength = std::max(1, static_cast<int>(sampleRate * rampSeconds));
    reset();
}

void SmoothedValue::reset() noexcept {
    current = target;
    samplesLeft = 0;
}

void SmoothedValue::setTarget(float newTarget) noexcept {
    if (newTarget == target) {
        return;
    }
    target = newTarget;
    samplesLeft = rampLength;
    step = (target - current) / static_cast<float>(rampLength);
}

float SmoothedValue::next() noexcept {
    if (samplesLeft == 0) {
        return current;
    }
    --samplesLeft;
    // Landing exactly on the target avoids accumulated rounding errors.
    current = samplesLeft == 0 ? target : current + step;
    return current;
}

} // namespace valtor::engine
