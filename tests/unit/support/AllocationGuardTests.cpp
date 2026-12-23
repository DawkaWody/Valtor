#include "tests/support/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using valtor::tests::AllocationGuard;

TEST_CASE("AllocationGuard notices allocations", "[support]") {
    std::vector<float> samples;

    const AllocationGuard guard;
    samples.resize(1024);
    const int allocations = guard.allocationCount();

    CHECK(allocations > 0);
}
