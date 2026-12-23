#pragma once

namespace valtor::engine {

/// Finds where a rising function crosses zero by halving the range repeatedly.
/// Slow but certain, for preparing tables outside the audio thread.
template <typename Function>
[[nodiscard]] double findRootOfRising(double low, double high, const Function& function) {
    constexpr int numHalvings = 45; // Leaves one part in 10^13 of the range.
    for (int i = 0; i < numHalvings; ++i) {
        const double middle = 0.5 * (low + high);
        (function(middle) < 0.0 ? low : high) = middle;
    }
    return 0.5 * (low + high);
}

} // namespace valtor::engine
