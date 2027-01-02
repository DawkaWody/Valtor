#pragma once

#include "engine/modulators/ModulatorDescription.h"

#include <cstdint>
#include <span>

namespace valtor::engine {

/// The value of an LFO from -1 to 1. Whole numbers of the position are complete
/// cycles. Random values depend only on the cycle and the seed, so a song sounds
/// the same every time.
[[nodiscard]] float lfoValue(LfoShape shape, double position, std::uint64_t seed) noexcept;

/// The level of a sequencer. Whole numbers of the position are steps, and the list
/// of levels repeats. Glide from 0 to 1 is the share of a step spent on the way from
/// the level before.
[[nodiscard]] float
sequencerValue(std::span<const float> levels, double position, float glide) noexcept;

} // namespace valtor::engine
