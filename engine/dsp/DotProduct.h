#pragma once

#include <span>

namespace valtor::engine {

/// Multiplies two equally long sequences and adds up the results. Always
/// compiled with optimisation, because long sums dominate the processing time.
[[nodiscard]] float dotProduct(std::span<const float> a, std::span<const float> b) noexcept;

} // namespace valtor::engine
