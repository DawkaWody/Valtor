#include "tests/support/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <vector>

using valtor::tests::AllocationGuard;

TEST_CASE("AllocationGuard notices allocations", "[support]") {
    std::vector<float> samples;

    const AllocationGuard guard;
    samples.resize(1024);
    const int allocations = guard.allocationCount();

    CHECK(allocations > 0);
}

#ifdef VALTOR_COUNT_MALLOC
TEST_CASE("AllocationGuard notices memory taken without new", "[support]") {
    void* volatile memory = nullptr; // Keeps the compiler from removing the call.

    const AllocationGuard guard;
    memory = std::malloc(1024);
    const int allocations = guard.allocationCount();
    std::free(memory);

    CHECK(allocations > 0);
}
#endif
