#include "engine/units/drive/RoundFuzzUnit.h"
#include "tests/support/ToneAnalysis.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>

using Catch::Matchers::WithinAbs;
using valtor::engine::RoundFuzzUnit;
using namespace valtor::tests;

namespace {

struct Knobs {
    float fuzz = 7.0F;
    float tone = 6.0F;
    float level = 5.0F;
};

std::vector<float> play(const Knobs& knobs, const Tone& tone) {
    RoundFuzzUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 100, .numChannels = 1});
    unit.setParameter(RoundFuzzUnit::fuzz, knobs.fuzz);
    unit.setParameter(RoundFuzzUnit::tone, knobs.tone);
    unit.setParameter(RoundFuzzUnit::level, knobs.level);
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

TEST_CASE("RoundFuzzUnit cleans up when the guitar is turned down", "[engine][units]") {
    const double loud = distortion({}, {.frequency = 220.0, .amplitude = 0.25});
    const double quiet = distortion({}, {.frequency = 220.0, .amplitude = 0.025});

    CHECK(loud > 0.35);
    CHECK(quiet < 0.05);
}

TEST_CASE("RoundFuzzUnit squashes loud notes", "[engine][units]") {
    const auto note = [](double amplitude) {
        return rootMeanSquare(play({}, {.frequency = 220.0, .amplitude = amplitude}));
    };

    CHECK(decibels(note(1.0) / note(0.1)) < 1.0);
    CHECK(decibels(note(0.01) / note(0.001)) > 18.0);
}

TEST_CASE("RoundFuzzUnit clips lopsidedly but without an offset", "[engine][units]") {
    constexpr Tone tone{.frequency = 220.0, .amplitude = 0.25};

    const auto output = play({}, tone);

    const double fundamental = amplitudeAt(output, 220.0, tone.sampleRate);
    CHECK(amplitudeAt(output, 440.0, tone.sampleRate) > 0.02 * fundamental);
    CHECK(amplitudeAt(output, 660.0, tone.sampleRate) > 0.2 * fundamental);
    CHECK(std::abs(mean(output)) < 1e-4);
}

TEST_CASE("RoundFuzzUnit has full bass and soft highs", "[engine][units]") {
    const double bass = quietGainDb({}, 100.0);
    const double middle = quietGainDb({}, 800.0);
    const double high = quietGainDb({}, 6000.0);

    CHECK_THAT(bass, WithinAbs(middle, 3.0));
    CHECK(high < middle - 10.0);
}

TEST_CASE("RoundFuzzUnit gets fuzzier with more fuzz", "[engine][units]") {
    constexpr Tone tone{.frequency = 220.0, .amplitude = 0.05};

    const double low = distortion({.fuzz = 0.0F}, tone);
    const double middle = distortion({.fuzz = 7.0F}, tone);
    const double high = distortion({.fuzz = 10.0F}, tone);

    CHECK(middle > 1.5 * low);
    CHECK(high > 1.2 * middle);
}

TEST_CASE("RoundFuzzUnit tone knob moves only the highs", "[engine][units]") {
    const Knobs dark{.tone = 0.0F};
    const Knobs bright{.tone = 10.0F};

    CHECK(quietGainDb(bright, 3000.0) > quietGainDb(dark, 3000.0) + 8.0);
    CHECK_THAT(quietGainDb(bright, 100.0), WithinAbs(quietGainDb(dark, 100.0), 1.0));
}

TEST_CASE("RoundFuzzUnit default settings are about as loud as no effect", "[engine][units]") {
    const double frequency = GENERATE(110.0, 220.0, 440.0);
    CAPTURE(frequency);
    // Peaks of a guitar decay quickly, so on average it is quieter than -12 dBFS.
    const Tone tone{.frequency = frequency, .amplitude = 0.1};

    const double change =
        decibels(rootMeanSquare(play({}, tone)) * std::sqrt(2.0) / tone.amplitude);

    CHECK_THAT(change, WithinAbs(0.0, 4.0));
}

TEST_CASE("RoundFuzzUnit sounds the same at all sample rates", "[engine][units]") {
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

TEST_CASE("RoundFuzzUnit knobs move without clicks", "[engine][units]") {
    const int parameter = GENERATE(0, 1, 2);
    CAPTURE(parameter);
    constexpr Tone tone{.frequency = 110.0, .amplitude = 0.001};
    RoundFuzzUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 6000, .numChannels = 1});

    const auto output = playToneWithKnobJumps(unit, tone, parameter, 0.0F, 10.0F);

    // Compared with the output, because the fuzz makes quiet notes much louder.
    const double loudest = std::ranges::max(output);
    CHECK(decibels(clickLevel(output, tone.sampleRate) / loudest) < -45.0);
}
