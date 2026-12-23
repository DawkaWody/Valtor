#include "engine/units/utility/LevelUnit.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::LevelUnit;
using valtor::tests::TestAudio;

namespace {

constexpr int blockSize = 64;

LevelUnit& prepared(LevelUnit& unit) {
    unit.prepare({.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 2});
    return unit;
}

} // namespace

TEST_CASE("LevelUnit leaves the signal unchanged at 0 dB", "[engine][units]") {
    LevelUnit unit;
    TestAudio audio{2, blockSize, 0.5F};

    prepared(unit).process(audio.block());

    CHECK(audio.channel(0) == std::vector<float>(blockSize, 0.5F));
    CHECK(audio.channel(1) == std::vector<float>(blockSize, 0.5F));
}

TEST_CASE("LevelUnit applies its level to every channel", "[engine][units]") {
    LevelUnit unit;
    prepared(unit).setParameter(LevelUnit::level, -20.0F);
    unit.reset();
    TestAudio audio{2, blockSize, 1.0F};

    unit.process(audio.block());

    CHECK_THAT(audio.channel(0).back(), WithinAbs(0.1, 1e-5));
    CHECK_THAT(audio.channel(1).back(), WithinAbs(0.1, 1e-5));
}

TEST_CASE("LevelUnit clamps levels above its range", "[engine][units]") {
    LevelUnit unit;
    prepared(unit).setParameter(LevelUnit::level, 500.0F);
    unit.reset();
    TestAudio audio{1, blockSize, 1.0F};

    unit.process(audio.block());

    CHECK_THAT(audio.channel(0).back(), WithinAbs(3.98107, 1e-4)); // +12 dB
}
