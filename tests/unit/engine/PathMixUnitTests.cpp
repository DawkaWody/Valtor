#include "engine/units/utility/PathMixUnit.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::PathMixUnit;
using valtor::engine::ProcessSpec;
using valtor::tests::TestAudio;

namespace {

constexpr int blockSize = 64;
constexpr ProcessSpec spec{.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 2};

} // namespace

TEST_CASE("Two paths at their default level sound like the unsplit chain", "[engine][units]") {
    PathMixUnit mix{0};
    mix.prepare(spec);
    TestAudio audio{2, blockSize, 1.0F};

    mix.process(audio.block());

    CHECK_THAT(2.0F * audio.channel(0).front(), WithinAbs(1.0, 0.01));
    CHECK(audio.channel(0) == audio.channel(1));
}

TEST_CASE("PathMixUnit keeps the same power wherever it is panned", "[engine][units]") {
    const float pan = GENERATE(-100.0F, -40.0F, 0.0F, 70.0F, 100.0F);
    CAPTURE(pan);
    PathMixUnit mix{0};
    mix.setParameter(PathMixUnit::level, 0.0F);
    mix.setParameter(PathMixUnit::pan, pan);
    mix.prepare(spec);
    TestAudio audio{2, blockSize, 1.0F};

    mix.process(audio.block());

    const float left = audio.channel(0).back();
    const float right = audio.channel(1).back();
    CHECK_THAT(left * left + right * right, WithinAbs(2.0, 1e-4));
    CHECK((pan < 0.0F) == (left > right));
}

TEST_CASE("PathMixUnit moves without a click", "[engine][units]") {
    PathMixUnit mix{1};
    mix.setParameter(PathMixUnit::level, 0.0F);
    mix.prepare(spec);
    mix.setParameter(PathMixUnit::pan, 100.0F);
    float previous = 1.0F;
    float largestStep = 0.0F;

    for (int i = 0; i < 20; ++i) {
        TestAudio audio{2, blockSize, 1.0F};
        mix.process(audio.block());
        for (const float sample : audio.channel(0)) {
            largestStep = std::max(largestStep, std::abs(sample - previous));
            previous = sample;
        }
    }

    CHECK_THAT(previous, WithinAbs(0.0, 1e-6));
    CHECK(largestStep < 0.01F);
}
