#include "engine/dsp/DelayTimeFade.h"

namespace valtor::engine {

void DelayTimeFade::prepare(double sampleRate) noexcept {
    step = static_cast<float>(1.0 / (fadeSeconds * sampleRate));
    reset();
}

void DelayTimeFade::reset() noexcept {
    previousValue = target;
    nextValue = target;
    progress = 1.0F;
}

bool DelayTimeFade::startFade() noexcept {
    previousValue = nextValue;
    nextValue = target;
    progress = 0.0F;
    return true;
}

} // namespace valtor::engine
