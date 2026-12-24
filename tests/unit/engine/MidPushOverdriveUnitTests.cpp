#include "engine/units/drive/MidPushOverdriveUnit.h"
#include "tests/support/ToneAnalysis.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::MidPushOverdriveUnit;
using namespace valtor::tests;

namespace {

struct Knobs {
    float drive = 5.0F;
    float tone = 5.0F;
    float level = 5.0F;
};

std::vector<float> play(const Knobs& knobs, const Tone& tone) {
    MidPushOverdriveUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 100, .numChannels = 1});
    unit.setParameter(MidPushOverdriveUnit::drive, knobs.drive);
    unit.setParameter(MidPushOverdriveUnit::tone, knobs.tone);
    unit.setParameter(MidPushOverdriveUnit::level, knobs.level);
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

TEST_CASE("MidPushOverdriveUnit makes the middle stand out", "[engine][units]") {
    const Knobs knobs{};

    const double bass = quietGainDb(knobs, 80.0);
    const double middle = quietGainDb(knobs, 800.0);
    const double high = quietGainDb(knobs, 8000.0);

    CHECK(middle > bass + 10.0);
    CHECK(middle > high + 10.0);
}

TEST_CASE("MidPushOverdriveUnit distorts more with more drive", "[engine][units]") {
    constexpr Tone tone{.frequency = 440.0, .amplitude = 0.03};

    const double low = distortion({.drive = 0.0F}, tone);
    const double middle = distortion({.drive = 5.0F}, tone);
    const double high = distortion({.drive = 10.0F}, tone);

    CHECK(low < 0.02);
    CHECK(middle > 2.0 * low);
    CHECK(high > 1.1 * middle);
}

TEST_CASE("MidPushOverdriveUnit clips bass less than middle", "[engine][units]") {
    const double bass = distortion({}, {.frequency = 82.0, .amplitude = 0.05});
    const double middle = distortion({}, {.frequency = 700.0, .amplitude = 0.05});

    CHECK(bass < 0.5 * middle);
}

TEST_CASE("MidPushOverdriveUnit clips symmetrically", "[engine][units]") {
    constexpr Tone tone{.frequency = 440.0, .amplitude = 0.25};

    const auto output = play({}, tone);

    const double fundamental = amplitudeAt(output, 440.0, tone.sampleRate);
    CHECK(amplitudeAt(output, 880.0, tone.sampleRate) < 1e-4 * fundamental);
    CHECK(amplitudeAt(output, 1320.0, tone.sampleRate) > 0.05 * fundamental);
    CHECK(std::abs(mean(output)) < 1e-5);
}

TEST_CASE("MidPushOverdriveUnit tone knob moves the highs", "[engine][units]") {
    const Knobs dark{.tone = 0.0F};
    const Knobs bright{.tone = 10.0F};

    CHECK(quietGainDb(bright, 3000.0) > quietGainDb(dark, 3000.0) + 10.0);
    CHECK_THAT(quietGainDb(bright, 100.0), WithinAbs(quietGainDb(dark, 100.0), 1.0));
}

TEST_CASE("MidPushOverdriveUnit level sets loudness without changing tone", "[engine][units]") {
    constexpr Tone tone{.frequency = 440.0, .amplitude = 0.25};

    const auto quiet = play({.level = 5.0F}, tone);
    const auto loud = play({.level = 10.0F}, tone);

    CHECK(play({.level = 0.0F}, tone) == std::vector<float>(24000, 0.0F));
    CHECK_THAT(decibels(rootMeanSquare(loud) / rootMeanSquare(quiet)), WithinAbs(12.0, 0.1));
    CHECK_THAT(
        totalHarmonicDistortion(loud, tone), WithinAbs(totalHarmonicDistortion(quiet, tone), 0.001)
    );
}

TEST_CASE("MidPushOverdriveUnit sounds the same at all sample rates", "[engine][units]") {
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

TEST_CASE("MidPushOverdriveUnit knobs move without clicks", "[engine][units]") {
    const int parameter = GENERATE(0, 1, 2);
    CAPTURE(parameter);
    constexpr Tone tone{.frequency = 110.0, .amplitude = 0.01};
    MidPushOverdriveUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 6000, .numChannels = 1});
    // The limit below compares with the input, so the output has to be about as loud.
    unit.setParameter(MidPushOverdriveUnit::level, 5.0F);
    unit.reset();

    const auto output = playToneWithKnobJumps(unit, tone, parameter, 0.0F, 10.0F);

    CHECK(decibels(clickLevel(output, tone.sampleRate) / tone.amplitude) < -50.0);
}
