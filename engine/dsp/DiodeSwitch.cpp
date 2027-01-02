#include "engine/dsp/DiodeSwitch.h"

#include <algorithm>
#include <cmath>

namespace valtor::engine {

namespace {

constexpr double rampSeconds = 0.02;

} // namespace

DiodeSwitch::DiodeSwitch(const MakeUpGains& makeUpGains) noexcept
    : gains(makeUpGains)
    , from{.pair = diodePair(DiodeKind::silicon), .gain = makeUpGains[0]}
    , to(from)
    , now(from) {}

void DiodeSwitch::prepare(double sampleRate) noexcept {
    rampLength = std::max(1, static_cast<int>(sampleRate * rampSeconds));
    reset();
}

void DiodeSwitch::reset() noexcept {
    samplesLeft = 0;
    now = to;
}

void DiodeSwitch::choose(float value) noexcept {
    const auto index = static_cast<std::size_t>(std::lround(value));
    from = now;
    to = {.pair = diodePairs[index], .gain = gains[index]};
    samplesLeft = rampLength;
}

void DiodeSwitch::advance() noexcept {
    --samplesLeft;
    if (samplesLeft <= 0) {
        samplesLeft = 0;
        now = to;
        return;
    }
    const double share = 1.0 - static_cast<double>(samplesLeft) / rampLength;
    now.pair.slopeVolts = std::lerp(from.pair.slopeVolts, to.pair.slopeVolts, share);
    now.gain = std::lerp(from.gain, to.gain, share);
    // The saturation currents are many powers of ten apart.
    now.pair.saturationAmperes =
        from.pair.saturationAmperes *
        std::pow(to.pair.saturationAmperes / from.pair.saturationAmperes, share);
}

} // namespace valtor::engine
