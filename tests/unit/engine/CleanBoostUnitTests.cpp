#include "engine/units/drive/CleanBoostUnit.h"
#include "tests/support/ToneAnalysis.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>

using Catch::Matchers::WithinAbs;
using valtor::engine::CleanBoostUnit;
using namespace valtor::tests;

namespace {

struct Knobs {
    float boost = 8.0F;
    float bass = 0.0F;
    float treble = 0.0F;
};

std::vector<float> play(const Knobs& knobs, const Tone& tone) {
    CleanBoostUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 100, .numChannels = 1});
    unit.setParameter(CleanBoostUnit::boost, knobs.boost);
    unit.setParameter(CleanBoostUnit::bass, knobs.bass);
    unit.setParameter(CleanBoostUnit::treble, knobs.treble);
    unit.reset();
    return playTone(unit, tone);
}

/// Gain for a signal too quiet to be clipped.
double quietGainDb(const Knobs& knobs, double frequency, double sampleRate = 48000.0) {
    const Tone tone{.frequency = frequency, .amplitude = 0.001, .sampleRate = sampleRate};
    return decibels(amplitudeAt(play(knobs, tone), frequency, sampleRate) / tone.amplitude);
}

double distortion(const Knobs& knobs, const Tone& tone) {
    return totalHarmonicDistortion(play(knobs, tone), tone);
}

} // namespace

TEST_CASE("CleanBoostUnit raises all frequencies by its boost", "[engine][units]") {
    const float boost = GENERATE(0.0F, 8.0F, 20.0F);
    const double frequency = GENERATE(82.0, 1000.0, 10000.0);
    CAPTURE(boost, frequency);

    const double gain = quietGainDb({.boost = boost}, frequency);

    CHECK_THAT(gain, WithinAbs(static_cast<double>(boost), 0.1));
}

TEST_CASE("CleanBoostUnit stays clean at its default settings", "[engine][units]") {
    // As loud as a guitar can get before the input clips.
    CHECK(distortion({}, {.frequency = 440.0, .amplitude = 1.0}) < 1e-5);
}

TEST_CASE("CleanBoostUnit never gets louder than its supply allows", "[engine][units]") {
    constexpr double maximumVolts = 3.5;
    const Knobs everythingUp{.boost = 20.0F, .bass = 10.0F, .treble = 10.0F};

    const auto output = play(everythingUp, {.frequency = 110.0, .amplitude = 1.0});

    const auto [lowest, highest] = std::ranges::minmax(output);
    // The filters of the oversampling ring a little on steep edges.
    CHECK(highest < 1.25 * maximumVolts);
    CHECK(lowest > -1.25 * maximumVolts);
    CHECK(std::abs(mean(output)) < 1e-4);
}

TEST_CASE("CleanBoostUnit tone knobs move bass and treble apart", "[engine][units]") {
    const double flat = quietGainDb({}, 60.0);

    CHECK_THAT(quietGainDb({.bass = 10.0F}, 60.0), WithinAbs(flat + 8.5, 1.5));
    CHECK_THAT(quietGainDb({.bass = -10.0F}, 60.0), WithinAbs(flat - 8.5, 1.5));
    CHECK_THAT(quietGainDb({.bass = 10.0F}, 4000.0), WithinAbs(8.0, 0.5));
    CHECK_THAT(quietGainDb({.treble = 10.0F}, 8000.0), WithinAbs(16.5, 1.5));
    CHECK_THAT(quietGainDb({.treble = -10.0F}, 8000.0), WithinAbs(-0.5, 1.5));
    CHECK_THAT(quietGainDb({.treble = 10.0F}, 100.0), WithinAbs(8.0, 0.5));
}

TEST_CASE("CleanBoostUnit sounds the same at all sample rates", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 96000.0);
    const Tone reference{.frequency = 440.0, .amplitude = 0.25, .sampleRate = 48000.0};
    const Tone other{.frequency = 440.0, .amplitude = 0.25, .sampleRate = sampleRate};
    CAPTURE(sampleRate);

    CHECK_THAT(distortion({}, other), WithinAbs(distortion({}, reference), 0.003));
    for (const double frequency : {100.0, 1000.0, 5000.0}) {
        CAPTURE(frequency);
        CHECK_THAT(
            quietGainDb({}, frequency, sampleRate), WithinAbs(quietGainDb({}, frequency), 0.3)
        );
    }
}

TEST_CASE("CleanBoostUnit knobs move without clicks", "[engine][units]") {
    const int parameter = GENERATE(0, 1, 2);
    CAPTURE(parameter);
    constexpr Tone tone{.frequency = 110.0, .amplitude = 0.01};
    CleanBoostUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 6000, .numChannels = 1});

    const auto output = playToneWithKnobJumps(unit, tone, parameter, -10.0F, 10.0F);

    CHECK(decibels(clickLevel(output, tone.sampleRate) / tone.amplitude) < -50.0);
}
