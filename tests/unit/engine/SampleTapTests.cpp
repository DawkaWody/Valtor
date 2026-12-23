#include "engine/analysis/SampleTap.h"
#include "tests/support/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <numeric>
#include <thread>
#include <vector>

using valtor::engine::SampleTap;
using valtor::tests::AllocationGuard;

namespace {

/// Whole numbers counting up, so that every sample shows its position.
std::vector<float> countUp(std::size_t length, float first) {
    std::vector<float> result(length);
    std::iota(result.begin(), result.end(), first);
    return result;
}

bool isCountingUp(const std::vector<float>& samples) {
    return std::ranges::adjacent_find(samples, [](float a, float b) { return b != a + 1.0F; }) ==
           samples.end();
}

} // namespace

TEST_CASE("SampleTap gives the newest samples in order", "[engine][analysis]") {
    const std::size_t blockSize = GENERATE(1U, 100U, 512U, 50000U);
    CAPTURE(blockSize);
    SampleTap tap;
    float next = 1.0F;
    for (std::size_t pushed = 0; pushed < 70000; pushed += blockSize) {
        tap.push(countUp(blockSize, next));
        next += static_cast<float>(blockSize);
    }
    std::vector<float> latest(SampleTap::maximumCopyLength);

    const bool isComplete = tap.copyLatest(latest);

    CHECK(isComplete);
    CHECK(latest.back() == next - 1.0F);
    CHECK(isCountingUp(latest));
}

TEST_CASE("SampleTap starts with silence", "[engine][analysis]") {
    SampleTap tap;
    tap.push(countUp(2, 1.0F));
    std::vector<float> latest(4, 9.0F);

    const bool isComplete = tap.copyLatest(latest);

    CHECK(isComplete);
    CHECK(latest == std::vector<float>{0.0F, 0.0F, 1.0F, 2.0F});
}

TEST_CASE("SampleTap never presents mixed samples as good ones", "[engine][analysis]") {
    SampleTap tap;
    std::atomic<bool> hasFinished{false};
    std::thread writer{[&] {
        // Stays below the point where decimals can no longer count in ones.
        for (int block = 0; block < 30000; ++block) {
            tap.push(countUp(256, static_cast<float>(block) * 256.0F));
        }
        hasFinished = true;
    }};
    int mixedCopies = 0;

    std::vector<float> latest(SampleTap::maximumCopyLength);
    while (!hasFinished) {
        const bool isComplete = tap.copyLatest(latest);
        // Until the tap has filled up, the copy starts with silence.
        const bool isFull = latest.front() > 0.0F;
        mixedCopies += isComplete && isFull && !isCountingUp(latest) ? 1 : 0;
    }
    writer.join();

    CHECK(mixedCopies == 0);
}

TEST_CASE("SampleTap does not allocate while running", "[engine][analysis]") {
    SampleTap tap;
    const std::vector<float> samples(512, 0.5F);
    std::vector<float> latest(8192);

    const AllocationGuard guard;
    tap.push(samples);
    const bool isComplete = tap.copyLatest(latest);

    CHECK(isComplete);
    CHECK(guard.allocationCount() == 0);
}
