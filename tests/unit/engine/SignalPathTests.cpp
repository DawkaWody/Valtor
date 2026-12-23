#include "engine/core/SignalPath.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::SignalPath;
using valtor::tests::AllocationGuard;
using valtor::tests::TestAudio;

namespace {

constexpr int blockSize = 64;

void prepare(SignalPath& path) {
    path.prepare(48000.0, blockSize, 2);
}

} // namespace

TEST_CASE("SignalPath sends a mono input to both outputs", "[engine][core]") {
    SignalPath path;
    prepare(path);
    TestAudio audio{2, blockSize};
    std::ranges::fill(audio.channel(0), 0.5F);
    std::ranges::fill(audio.channel(1), 0.9F); // Left over from the host, not input.

    path.process(audio.block(), 1);

    CHECK(audio.channel(0) == std::vector<float>(blockSize, 0.5F));
    CHECK(audio.channel(1) == std::vector<float>(blockSize, 0.5F));
}

TEST_CASE("SignalPath averages a stereo input to mono", "[engine][core]") {
    SignalPath path;
    prepare(path);
    TestAudio audio{2, blockSize};
    std::ranges::fill(audio.channel(0), 0.2F);
    std::ranges::fill(audio.channel(1), 0.6F);

    path.process(audio.block(), 2);

    CHECK_THAT(audio.channel(0).front(), WithinAbs(0.4, 1e-6));
    CHECK_THAT(audio.channel(1).front(), WithinAbs(0.4, 1e-6));
}

TEST_CASE("SignalPath is silent without an input", "[engine][core]") {
    SignalPath path;
    prepare(path);
    TestAudio audio{2, blockSize, 0.5F};

    path.process(audio.block(), 0);

    CHECK(audio.peak() == 0.0F);
}

TEST_CASE("SignalPath measures input after the input level", "[engine][core]") {
    SignalPath path;
    prepare(path);
    path.setInputLevel(-20.0F);
    path.setOutputLevel(-20.0F);
    path.reset();
    TestAudio audio{2, blockSize, 1.0F};

    path.process(audio.block(), 1);

    CHECK_THAT(path.inputMeter().takePeak(), WithinAbs(0.1, 1e-5));
    CHECK_THAT(path.outputMeter().takePeak(), WithinAbs(0.01, 1e-6));
}

TEST_CASE("SignalPath does not allocate while processing", "[engine][core][realtime]") {
    SignalPath path;
    prepare(path);
    TestAudio audio{2, blockSize, 0.5F};

    const AllocationGuard guard;
    path.setInputLevel(-6.0F);
    path.process(audio.block(), 1);
    const int allocations = guard.allocationCount();

    CHECK(allocations == 0);
}
