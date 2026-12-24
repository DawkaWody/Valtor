#include "engine/dsp/DotProduct.h"

#include <array>
#include <cassert>
#include <cstddef>

namespace valtor::engine {

float dotProduct(std::span<const float> a, std::span<const float> b) noexcept {
    assert(a.size() == b.size());
    // Independent sums let the compiler use vector instructions without being
    // allowed to reorder decimal additions.
    constexpr std::size_t numSums = 16;
    std::array<float, numSums> sums{};
    const float* const left = a.data();
    const float* const right = b.data();
    const std::size_t vectorLength = a.size() - a.size() % numSums;
    for (std::size_t i = 0; i < vectorLength; i += numSums) {
        for (std::size_t j = 0; j < numSums; ++j) {
            sums[j] += left[i + j] * right[i + j];
        }
    }

    float result = 0.0F;
    for (std::size_t i = vectorLength; i < a.size(); ++i) {
        result += left[i] * right[i];
    }
    for (const float sum : sums) {
        result += sum;
    }
    return result;
}

} // namespace valtor::engine
