#include "engine/modulators/EnvelopeFollower.h"
#include "engine/modulators/ModulatorShapes.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

using Catch::Matchers::WithinAbs;
using namespace valtor::engine;

namespace {

constexpr double sampleRate = 48000.0;

std::vector<float> note(float amplitude, double seconds) {
    std::vector<float> samples(static_cast<std::size_t>(seconds * sampleRate));
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double phase = 2.0 * std::numbers::pi * 110.0 * static_cast<double>(i) / sampleRate;
        samples[i] = amplitude * static_cast<float>(std::sin(phase));
    }
    return samples;
}

} // namespace

TEST_CASE("Every LFO shape repeats and stays within its range", "[engine][modulators]") {
    const auto shape = GENERATE(
        LfoShape::sine, LfoShape::triangle, LfoShape::rampUp, LfoShape::rampDown, LfoShape::square
    );
    CAPTURE(static_cast<int>(shape));
    float highest = -2.0F;
    float lowest = 2.0F;

    for (int i = 0; i < 1000; ++i) {
        const double position = i / 1000.0;
        const float value = lfoValue(shape, position, 0);
        highest = std::max(highest, value);
        lowest = std::min(lowest, value);
        CHECK_THAT(lfoValue(shape, position - 4.0, 0), WithinAbs(value, 1e-4));
    }

    CHECK_THAT(highest, WithinAbs(1.0, 0.01));
    CHECK_THAT(lowest, WithinAbs(-1.0, 0.01));
}

TEST_CASE(
    "A random LFO holds one value per cycle and repeats with the song", "[engine][modulators]"
) {
    const float value = lfoValue(LfoShape::random, 7.0, 3);

    CHECK(lfoValue(LfoShape::random, 7.9, 3) == value);
    CHECK(lfoValue(LfoShape::random, 8.0, 3) != value);
    CHECK(lfoValue(LfoShape::random, 7.0, 4) != value);
    CHECK(std::abs(value) <= 1.0F);
}

TEST_CASE("A sequencer plays its steps in a circle", "[engine][modulators]") {
    constexpr std::array levels{1.0F, -0.5F, 0.25F};

    CHECK(sequencerValue(levels, 0.0, 0.0F) == 1.0F);
    CHECK(sequencerValue(levels, 1.99, 0.0F) == -0.5F);
    CHECK(sequencerValue(levels, 5.5, 0.0F) == 0.25F);
    CHECK(sequencerValue(levels, 6.0, 0.0F) == 1.0F);
    CHECK(sequencerValue(levels, -1.0, 0.0F) == 0.25F);
}

TEST_CASE("Glide moves a sequencer gradually to the next step", "[engine][modulators]") {
    constexpr std::array levels{0.0F, 1.0F};

    CHECK_THAT(sequencerValue(levels, 1.0, 0.5F), WithinAbs(0.0, 1e-6));
    CHECK_THAT(sequencerValue(levels, 1.25, 0.5F), WithinAbs(0.5, 1e-6));
    CHECK_THAT(sequencerValue(levels, 1.5, 0.5F), WithinAbs(1.0, 1e-6));
    CHECK_THAT(sequencerValue(levels, 0.5, 1.0F), WithinAbs(0.5, 1e-6));
}

TEST_CASE(
    "An envelope follower rises with harder playing and falls in silence", "[engine][modulators]"
) {
    EnvelopeFollower soft;
    EnvelopeFollower hard;
    soft.setTimes(sampleRate, 10.0F, 200.0F);
    hard.setTimes(sampleRate, 10.0F, 200.0F);

    soft.listen(note(0.05F, 0.3));
    hard.listen(note(0.5F, 0.3));
    const float played = hard.value();
    hard.listen(std::vector<float>(static_cast<std::size_t>(0.2 * sampleRate)));

    CHECK_THAT(played / soft.value(), WithinAbs(10.0, 0.01));
    CHECK(played > 0.3F);
    CHECK_THAT(hard.value() / played, WithinAbs(1.0 / std::numbers::e, 0.01));
}

TEST_CASE("An envelope follower recovers from broken input", "[engine][modulators]") {
    EnvelopeFollower follower;
    follower.setTimes(sampleRate, 1.0F, 10.0F);

    follower.listen(std::array{std::numeric_limits<float>::quiet_NaN()});
    follower.listen(note(0.5F, 0.1));

    CHECK(follower.value() > 0.3F);
}
