#include "engine/units/amp/SparklingCleanAmpUnit.h"
#include "tests/support/ToneAnalysis.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::SparklingCleanAmpUnit;
using namespace valtor::tests;

namespace {

/// One knob that differs from the default sound.
struct Knob {
    int parameter;
    float value;
};

/// A guitar note played hard.
constexpr Tone hardNote{.frequency = 220.0, .amplitude = 0.25};

std::vector<float> play(std::initializer_list<Knob> knobs, const Tone& tone) {
    SparklingCleanAmpUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 100, .numChannels = 1});
    for (const auto& knob : knobs) {
        unit.setParameter(knob.parameter, knob.value);
    }
    unit.reset();
    return playTone(unit, tone);
}

double gainDb(std::initializer_list<Knob> knobs, double frequency, double sampleRate = 48000.0) {
    const Tone tone{.frequency = frequency, .amplitude = 0.01, .sampleRate = sampleRate};
    return decibels(amplitudeAt(play(knobs, tone), frequency, sampleRate) / tone.amplitude);
}

double distortionAtVolume(float volume, const Tone& tone = hardNote) {
    return totalHarmonicDistortion(play({{SparklingCleanAmpUnit::volume, volume}}, tone), tone);
}

/// How much a knob changes one frequency on its way from 1 to 9.
double knobEffectDb(int parameter, double frequency) {
    return gainDb({{parameter, 9.0F}}, frequency) - gainDb({{parameter, 1.0F}}, frequency);
}

} // namespace

TEST_CASE(
    "SparklingCleanAmpUnit is clean when quiet and breaks up when loud", "[engine][units][slow]"
) {
    const double clean = distortionAtVolume(3.5F);
    const double edge = distortionAtVolume(7.0F);
    const double loud = distortionAtVolume(10.0F);

    CHECK(clean < 0.015);
    CHECK(edge > 2.0 * clean);
    CHECK(edge < 0.08);
    CHECK(loud > 0.15);
}

TEST_CASE("SparklingCleanAmpUnit breaks up when a pedal pushes it", "[engine][units]") {
    constexpr Tone boosted{.frequency = 220.0, .amplitude = 1.0};

    CHECK(distortionAtVolume(5.0F, boosted) > 3.0 * distortionAtVolume(5.0F));
}

TEST_CASE("SparklingCleanAmpUnit adds mainly the second harmonic when clean", "[engine][units]") {
    const auto output = play({}, hardNote);

    const double second = amplitudeAt(output, 440.0, hardNote.sampleRate);
    const double third = amplitudeAt(output, 660.0, hardNote.sampleRate);
    CHECK(second > 3.0 * third);
}

TEST_CASE("SparklingCleanAmpUnit tone knobs move the right frequencies", "[engine][units][slow]") {
    CHECK(knobEffectDb(SparklingCleanAmpUnit::bass, 80.0) > 6.0);
    CHECK_THAT(knobEffectDb(SparklingCleanAmpUnit::bass, 5000.0), WithinAbs(0.0, 1.0));

    CHECK(knobEffectDb(SparklingCleanAmpUnit::mid, 400.0) > 4.0);
    CHECK(
        knobEffectDb(SparklingCleanAmpUnit::mid, 400.0) >
        knobEffectDb(SparklingCleanAmpUnit::mid, 80.0) + 3.0
    );

    CHECK(knobEffectDb(SparklingCleanAmpUnit::treble, 5000.0) > 10.0);
    CHECK_THAT(knobEffectDb(SparklingCleanAmpUnit::treble, 80.0), WithinAbs(0.0, 2.0));

    CHECK(knobEffectDb(SparklingCleanAmpUnit::presence, 5000.0) > 4.0);
    CHECK_THAT(knobEffectDb(SparklingCleanAmpUnit::presence, 80.0), WithinAbs(0.0, 0.5));
}

TEST_CASE("SparklingCleanAmpUnit is silent with volume or master at zero", "[engine][units]") {
    const int parameter =
        GENERATE(int{SparklingCleanAmpUnit::volume}, int{SparklingCleanAmpUnit::master});
    CAPTURE(parameter);

    const auto output = play({{parameter, 0.0F}}, hardNote);

    CHECK(rootMeanSquare(output) < 1e-6);
}

TEST_CASE("SparklingCleanAmpUnit puts no DC on its output", "[engine][units]") {
    const float volume = GENERATE(3.5F, 10.0F);
    CAPTURE(volume);

    const auto output = play({{SparklingCleanAmpUnit::volume, volume}}, hardNote);

    CHECK(std::abs(mean(output)) < 1e-4);
}

TEST_CASE("SparklingCleanAmpUnit sounds the same at all sample rates", "[engine][units][slow]") {
    const double sampleRate = GENERATE(44100.0, 96000.0);
    CAPTURE(sampleRate);
    Tone otherNote = hardNote;
    otherNote.sampleRate = sampleRate;

    CHECK_THAT(distortionAtVolume(8.0F, otherNote), WithinAbs(distortionAtVolume(8.0F), 0.003));
    for (const double frequency : {100.0, 1000.0, 10000.0}) {
        CAPTURE(frequency);
        CHECK_THAT(gainDb({}, frequency, sampleRate), WithinAbs(gainDb({}, frequency), 0.2));
    }
}

TEST_CASE("SparklingCleanAmpUnit knobs move without clicks", "[engine][units]") {
    const int parameter = GENERATE(0, 1, 2, 3, 4, 5);
    CAPTURE(parameter);
    constexpr Tone tone{.frequency = 110.0, .amplitude = 0.05};
    SparklingCleanAmpUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 6000, .numChannels = 1});

    const auto output = playToneWithKnobJumps(unit, tone, parameter, 1.0F, 6.0F);

    CHECK(decibels(clickLevel(output, tone.sampleRate) / tone.amplitude) < -50.0);
}
