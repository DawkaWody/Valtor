#include "engine/modulators/ModulatorShapes.h"

#include "engine/dsp/LowFrequencyOscillator.h"

#include <cmath>
#include <cstddef>
#include <numbers>

namespace valtor::engine {

namespace {

/// Evenly spread from -1 to 1. Uses the SplitMix64 generator by Sebastiano Vigna,
/// which is in the public domain.
float randomValue(std::int64_t cycle, std::uint64_t seed) noexcept {
    std::uint64_t bits = static_cast<std::uint64_t>(cycle) + (seed + 1) * 0x9E3779B97F4A7C15ULL;
    bits = (bits ^ (bits >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    bits = (bits ^ (bits >> 27U)) * 0x94D049BB133111EBULL;
    bits ^= bits >> 31U;
    constexpr double scale = 1.0 / 9007199254740992.0; // 2 to the power of -53.
    return static_cast<float>(2.0 * static_cast<double>(bits >> 11U) * scale - 1.0);
}

} // namespace

float lfoValue(LfoShape shape, double position, std::uint64_t seed) noexcept {
    const double cycle = std::floor(position);
    const double phase = position - cycle;
    switch (shape) {
    case LfoShape::sine:
        return static_cast<float>(std::sin(2.0 * std::numbers::pi * phase));
    case LfoShape::triangle:
        return static_cast<float>(triangleWave(phase));
    case LfoShape::rampUp:
        return static_cast<float>(2.0 * phase - 1.0);
    case LfoShape::rampDown:
        return static_cast<float>(1.0 - 2.0 * phase);
    case LfoShape::square:
        return phase < 0.5 ? 1.0F : -1.0F;
    case LfoShape::random:
        return randomValue(static_cast<std::int64_t>(cycle), seed);
    }
    return 0.0F;
}

float sequencerValue(std::span<const float> levels, double position, float glide) noexcept {
    if (levels.empty()) {
        return 0.0F;
    }
    const double step = std::floor(position);
    const auto count = static_cast<std::int64_t>(levels.size());
    const auto remainder = static_cast<std::int64_t>(step) % count;
    const auto index = static_cast<std::size_t>(remainder < 0 ? remainder + count : remainder);
    const float level = levels[index];
    const auto progress = static_cast<float>(position - step);
    if (progress >= glide) {
        return level;
    }
    const float previous = levels[index == 0 ? levels.size() - 1 : index - 1];
    return std::lerp(previous, level, progress / glide);
}

} // namespace valtor::engine
