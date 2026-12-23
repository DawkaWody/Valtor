#include "engine/dsp/DotProduct.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <numeric>
#include <vector>

using valtor::engine::dotProduct;

TEST_CASE("dotProduct includes every element at any length", "[engine][dsp]") {
    const std::size_t length = GENERATE(0U, 1U, 15U, 16U, 17U, 100U);
    CAPTURE(length);
    std::vector<float> numbers(length);
    std::iota(numbers.begin(), numbers.end(), 1.0F);
    const std::vector<float> twos(length, 2.0F);

    const float result = dotProduct(numbers, twos);

    // Whole numbers this small are exact as decimals.
    CHECK(result == static_cast<float>(length * (length + 1)));
}
