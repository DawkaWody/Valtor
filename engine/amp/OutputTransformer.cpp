#include "engine/amp/OutputTransformer.h"

#include <array>
#include <numbers>

namespace valtor::engine {

namespace {

constexpr double fullRangeBassFrequency = 12.0;

/// What a transformer with too little iron does. All values are estimates.
struct CoreSize {
    /// Corner of the bass loss for quiet sound.
    double bassFrequency;
    /// The core is full at full power when a note is this low.
    double saturationFrequency;
    double trebleFrequency;
};

/// In the order of TransformerKind, without the first.
constexpr std::array<CoreSize, numTransformerKinds - 1> coreSizes{{
    {.bassFrequency = 35.0, .saturationFrequency = 75.0, .trebleFrequency = 9000.0},
    {.bassFrequency = 90.0, .saturationFrequency = 150.0, .trebleFrequency = 6000.0},
}};

} // namespace

void OutputTransformer::prepare(double sampleRate) noexcept {
    dcBlocker.prepare(sampleRate, fullRangeBassFrequency);
    if (kind != TransformerKind::fullRange) {
        const auto& size = coreSizes[static_cast<std::size_t>(kind) - 1];
        treble.prepare(sampleRate, size.trebleFrequency);
        fluxStep = 2.0 * std::numbers::pi * size.saturationFrequency / sampleRate;
        bassLoss = size.bassFrequency / size.saturationFrequency;
    }
    reset();
}

void OutputTransformer::reset() noexcept {
    dcBlocker.reset();
    treble.reset();
    flux = 0.0;
}

} // namespace valtor::engine
