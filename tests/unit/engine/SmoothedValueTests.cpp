#include "engine/dsp/SmoothedValue.h"

#include <catch2/catch_test_macros.hpp>

using valtor::engine::SmoothedValue;

namespace {

constexpr double sampleRate = 1000.0;
constexpr int rampSamples = 20;

} // namespace

TEST_CASE("SmoothedValue rises steadily and lands exactly on its target", "[engine][dsp]") {
    SmoothedValue value{0.0F};
    value.prepare(sampleRate);
    value.setTarget(1.0F);

    float previous = 0.0F;
    for (int i = 0; i < rampSamples; ++i) {
        const float current = value.next();
        CHECK(current > previous);
        previous = current;
    }

    CHECK(previous == 1.0F);
    CHECK(value.next() == 1.0F);
}

TEST_CASE("SmoothedValue changes direction without a jump", "[engine][dsp]") {
    SmoothedValue value{0.0F};
    value.prepare(sampleRate);
    value.setTarget(1.0F);
    float before = 0.0F;
    for (int i = 0; i < rampSamples / 2; ++i) {
        before = value.next();
    }

    value.setTarget(0.0F);
    const float after = value.next();

    CHECK(after < before);
    CHECK(before - after < 0.1F);
}

TEST_CASE("SmoothedValue skips the ramp when reset", "[engine][dsp]") {
    SmoothedValue value{0.0F};
    value.prepare(sampleRate);
    value.setTarget(1.0F);

    value.reset();

    CHECK(value.next() == 1.0F);
}
