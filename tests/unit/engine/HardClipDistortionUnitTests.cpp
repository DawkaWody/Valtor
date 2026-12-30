#include "engine/units/drive/HardClipDistortionUnit.h"
#include "engine/units/drive/MidPushOverdriveUnit.h"
#include "tests/support/ToneAnalysis.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::HardClipDistortionUnit;
using namespace valtor::tests;

namespace {

struct Knobs {
    float distortion = 5.0F;
    float tone = 5.0F;
    float level = 5.0F;
};

std::vector<float> play(const Knobs& knobs, const Tone& tone) {
    HardClipDistortionUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 100, .numChannels = 1});
    unit.setParameter(HardClipDistortionUnit::distortion, knobs.distortion);
    unit.setParameter(HardClipDistortionUnit::tone, knobs.tone);
    unit.setParameter(HardClipDistortionUnit::level, knobs.level);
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

TEST_CASE("HardClipDistortionUnit is rougher than the overdrive", "[engine][units]") {
    constexpr Tone tone{.frequency = 220.0, .amplitude = 0.25};
    valtor::engine::MidPushOverdriveUnit overdrive;
    overdrive.prepare({.sampleRate = 48000.0, .maximumBlockSize = 100, .numChannels = 1});

    const double overdriven = totalHarmonicDistortion(playTone(overdrive, tone), tone);

    CHECK(distortion({}, tone) > 1.5 * overdriven);
}

TEST_CASE("HardClipDistortionUnit holds its level when the note gets louder", "[engine][units]") {
    const auto note = [](double amplitude) {
        return rootMeanSquare(play({}, {.frequency = 440.0, .amplitude = amplitude}));
    };

    CHECK(decibels(note(1.0) / note(0.1)) < 3.0);
    CHECK(decibels(note(0.01) / note(0.001)) > 18.0);
}

TEST_CASE("HardClipDistortionUnit distorts more with more distortion", "[engine][units]") {
    constexpr Tone tone{.frequency = 220.0, .amplitude = 0.05};

    const double low = distortion({.distortion = 0.0F}, tone);
    const double middle = distortion({.distortion = 5.0F}, tone);
    const double high = distortion({.distortion = 10.0F}, tone);

    CHECK(low < 0.05);
    CHECK(middle > 2.0 * low);
    CHECK(high > 1.2 * middle);
}

TEST_CASE("HardClipDistortionUnit clips symmetrically", "[engine][units]") {
    constexpr Tone tone{.frequency = 440.0, .amplitude = 0.25};

    const auto output = play({}, tone);

    const double fundamental = amplitudeAt(output, 440.0, tone.sampleRate);
    CHECK(amplitudeAt(output, 880.0, tone.sampleRate) < 1e-4 * fundamental);
    CHECK(amplitudeAt(output, 1320.0, tone.sampleRate) > 0.2 * fundamental);
    CHECK(std::abs(mean(output)) < 1e-5);
}

TEST_CASE("HardClipDistortionUnit tone knob moves only the highs", "[engine][units]") {
    const Knobs dark{.tone = 0.0F};
    const Knobs bright{.tone = 10.0F};

    CHECK(quietGainDb(bright, 5000.0) > quietGainDb(dark, 5000.0) + 15.0);
    CHECK_THAT(quietGainDb(bright, 100.0), WithinAbs(quietGainDb(dark, 100.0), 1.0));
}

TEST_CASE(
    "HardClipDistortionUnit default settings are about as loud as no effect", "[engine][units]"
) {
    const double frequency = GENERATE(110.0, 220.0, 440.0);
    CAPTURE(frequency);
    // Peaks of a guitar decay quickly, so on average it is quieter than -12 dBFS.
    const Tone tone{.frequency = frequency, .amplitude = 0.1};

    const double change =
        decibels(rootMeanSquare(play({}, tone)) * std::sqrt(2.0) / tone.amplitude);

    CHECK_THAT(change, WithinAbs(0.0, 4.0));
}

TEST_CASE("HardClipDistortionUnit sounds the same at all sample rates", "[engine][units]") {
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

TEST_CASE("HardClipDistortionUnit knobs move without clicks", "[engine][units]") {
    const int parameter = GENERATE(0, 1, 2);
    CAPTURE(parameter);
    constexpr Tone tone{.frequency = 110.0, .amplitude = 0.001};
    HardClipDistortionUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 6000, .numChannels = 1});

    const auto output = playToneWithKnobJumps(unit, tone, parameter, 0.0F, 10.0F);

    CHECK(decibels(clickLevel(output, tone.sampleRate) / tone.amplitude) < -50.0);
}
