#include "model/variations/RandomSequence.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>

using valtor::model::RandomSequence;

TEST_CASE("RandomSequence gives the published numbers on every system", "[model][variations]") {
    RandomSequence random{1234567};

    // From the reference program of SplitMix64.
    CHECK(random.nextBits() == 6457827717110365317U);
    CHECK(random.nextBits() == 3203168211198807973U);
    CHECK(random.nextBits() == 9817491932198370423U);
}

TEST_CASE("RandomSequence stays within its ranges and reaches all of them", "[model][variations]") {
    RandomSequence random{1};
    std::set<int> indices;
    float lowest = 1.0F;
    float highest = 0.0F;

    for (int i = 0; i < 1000; ++i) {
        indices.insert(random.nextIndex(5));
        const float share = random.nextShare();
        lowest = std::min(lowest, share);
        highest = std::max(highest, share);
    }

    CHECK(indices == std::set{0, 1, 2, 3, 4});
    CHECK(lowest >= 0.0F);
    CHECK(lowest < 0.05F);
    CHECK(highest < 1.0F);
    CHECK(highest > 0.95F);
}
