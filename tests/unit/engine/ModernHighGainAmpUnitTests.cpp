#include "engine/units/amp/ModernHighGainAmpUnit.h"
#include "engine/units/amp/SparklingCleanAmpUnit.h"
#include "engine/units/cabinet/OpenBackCabinetUnit.h"
#include "tests/support/ToneAnalysis.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <random>

using Catch::Matchers::WithinAbs;
using valtor::engine::ModernHighGainAmpUnit;
using valtor::engine::OpenBackCabinetUnit;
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

template <typename TestedUnit = ModernHighGainAmpUnit>
std::vector<float> play(std::initializer_list<Knob> knobs, const Tone& tone) {
    TestedUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 100, .numChannels = 1});
    for (const auto& knob : knobs) {
        unit.setParameter(knob.parameter, knob.value);
    }
    unit.reset();
    return playTone(unit, tone);
}

/// For a sound so quiet that no tube distorts.
double gainDb(std::initializer_list<Knob> knobs, double frequency, double sampleRate = 48000.0) {
    const Tone tone{.frequency = frequency, .amplitude = 1e-4, .sampleRate = sampleRate};
    return decibels(amplitudeAt(play(knobs, tone), frequency, sampleRate) / tone.amplitude);
}

double distortionAtGain(float gain, const Tone& tone = hardNote) {
    return totalHarmonicDistortion(play({{ModernHighGainAmpUnit::gain, gain}}, tone), tone);
}

/// How much a knob changes one frequency on its way from 1 to 9.
double knobEffectDb(int parameter, double frequency) {
    return gainDb({{parameter, 9.0F}}, frequency) - gainDb({{parameter, 1.0F}}, frequency);
}

double levelDb(double amplitude) {
    return decibels(rootMeanSquare(play({}, {.frequency = 220.0, .amplitude = amplitude})));
}

/// The level behind the cabinet with both units at their defaults.
template <typename Amp>
double levelThroughCabinetDb(TestAudio audio) {
    constexpr valtor::engine::ProcessSpec spec{
        .sampleRate = 48000.0, .maximumBlockSize = playbackBlockSize, .numChannels = 1
    };
    Amp amp;
    OpenBackCabinetUnit cabinet;
    amp.prepare(spec);
    cabinet.prepare(spec);
    playInBlocks(amp, audio);
    playInBlocks(cabinet, audio);
    return rmsDb(section(audio.channel(0), 0.5, 1.0, spec.sampleRate));
}

/// An open E5 chord with the harmonics of strings, as loud as a guitar played hard.
TestAudio powerChord() {
    constexpr double sampleRate = 48000.0;
    TestAudio audio{1, static_cast<int>(sampleRate)};
    double phaseOffset = 0.0;
    for (const double root : {82.4, 123.5, 164.8}) {
        for (int harmonic = 1; harmonic <= 20; ++harmonic) {
            phaseOffset += 1.7; // Any spread that keeps the harmonics from peaking together.
            for (std::size_t i = 0; i < audio.channel(0).size(); ++i) {
                const double cycles = root * harmonic * static_cast<double>(i) / sampleRate;
                audio.channel(0)[i] += static_cast<float>(
                    0.05 / harmonic * std::sin(2.0 * std::numbers::pi * cycles + phaseOffset)
                );
            }
        }
    }
    return audio;
}

TestAudio quietNoise(float level) {
    TestAudio audio{1, 48000};
    std::mt19937 random{1}; // NOLINT(cert-msc51-cpp): the same noise every time.
    std::normal_distribution<float> noise{0.0F, level};
    for (float& sample : audio.channel(0)) {
        sample = noise(random);
    }
    return audio;
}

} // namespace

TEST_CASE("ModernHighGainAmpUnit saturates far more than the clean amp", "[engine][units]") {
    const double cleanAmp =
        totalHarmonicDistortion(play<SparklingCleanAmpUnit>({}, hardNote), hardNote);

    CHECK(distortionAtGain(6.0F) > 0.2);
    CHECK(distortionAtGain(6.0F) > 15.0 * cleanAmp);
}

TEST_CASE("ModernHighGainAmpUnit reaches from crunch to full saturation", "[engine][units]") {
    constexpr Tone softNote{.frequency = 220.0, .amplitude = 0.02};

    const double low = distortionAtGain(2.0F, softNote);
    const double middle = distortionAtGain(6.0F, softNote);
    const double high = distortionAtGain(10.0F, softNote);

    CHECK(low < 0.02);
    CHECK(middle > 5.0 * low);
    CHECK(high > 1.3 * middle);
}

TEST_CASE("ModernHighGainAmpUnit sustains a note while its string fades", "[engine][units]") {
    // 20 dB quieter at the input.
    CHECK(levelDb(0.25) - levelDb(0.025) < 2.0);
}

TEST_CASE("ModernHighGainAmpUnit makes odd and even harmonics", "[engine][units]") {
    const auto output = play({}, hardNote);

    const double note = amplitudeAt(output, 220.0, hardNote.sampleRate);
    CHECK(decibels(amplitudeAt(output, 440.0, hardNote.sampleRate) / note) > -30.0);
    CHECK(decibels(amplitudeAt(output, 660.0, hardNote.sampleRate) / note) > -20.0);
}

TEST_CASE("ModernHighGainAmpUnit distorts bass less than mids", "[engine][units]") {
    // Quiet enough that only the filters in front of the tubes decide.
    constexpr double amplitude = 0.01;
    constexpr Tone lowNote{.frequency = 60.0, .amplitude = amplitude};
    constexpr Tone middleNote{.frequency = 600.0, .amplitude = amplitude};

    CHECK(distortionAtGain(6.0F, middleNote) > 3.0 * distortionAtGain(6.0F, lowNote));
}

TEST_CASE("ModernHighGainAmpUnit rolls off fizz", "[engine][units]") {
    CHECK(gainDb({}, 10000.0) < gainDb({}, 1000.0) - 15.0);
}

TEST_CASE("ModernHighGainAmpUnit is as loud as the clean amp", "[engine][units]") {
    const double difference = levelThroughCabinetDb<ModernHighGainAmpUnit>(powerChord()) -
                              levelThroughCabinetDb<SparklingCleanAmpUnit>(powerChord());

    CHECK_THAT(difference, WithinAbs(0.0, 2.5));
}

TEST_CASE("ModernHighGainAmpUnit is quiet at rest without a gate", "[engine][units]") {
    // -90 dBFS, the noise of a modest audio interface.
    const auto noise = quietNoise(3.2e-5F);

    const double distance = levelThroughCabinetDb<ModernHighGainAmpUnit>(powerChord()) -
                            levelThroughCabinetDb<ModernHighGainAmpUnit>(noise);

    CHECK(distance > 45.0);
}

TEST_CASE("ModernHighGainAmpUnit tone knobs move the right frequencies", "[engine][units][slow]") {
    CHECK(knobEffectDb(ModernHighGainAmpUnit::bass, 80.0) > 6.0);
    CHECK_THAT(knobEffectDb(ModernHighGainAmpUnit::bass, 5000.0), WithinAbs(0.0, 1.0));

    CHECK(knobEffectDb(ModernHighGainAmpUnit::mid, 600.0) > 4.5);
    CHECK(
        knobEffectDb(ModernHighGainAmpUnit::mid, 600.0) >
        knobEffectDb(ModernHighGainAmpUnit::mid, 80.0) + 3.0
    );

    CHECK(knobEffectDb(ModernHighGainAmpUnit::treble, 5000.0) > 7.0);
    CHECK_THAT(knobEffectDb(ModernHighGainAmpUnit::treble, 80.0), WithinAbs(0.0, 2.0));

    CHECK(knobEffectDb(ModernHighGainAmpUnit::presence, 5000.0) > 4.0);
    CHECK_THAT(knobEffectDb(ModernHighGainAmpUnit::presence, 80.0), WithinAbs(0.0, 0.5));

    CHECK(knobEffectDb(ModernHighGainAmpUnit::depth, 60.0) > 5.0);
    CHECK_THAT(knobEffectDb(ModernHighGainAmpUnit::depth, 2000.0), WithinAbs(0.0, 0.5));
}

TEST_CASE("ModernHighGainAmpUnit is silent with gain or master at zero", "[engine][units]") {
    const int parameter =
        GENERATE(int{ModernHighGainAmpUnit::gain}, int{ModernHighGainAmpUnit::master});
    CAPTURE(parameter);

    const auto output = play({{parameter, 0.0F}}, hardNote);

    CHECK(rootMeanSquare(output) < 1e-6);
}

TEST_CASE("ModernHighGainAmpUnit stays safe with all knobs up", "[engine][units]") {
    ModernHighGainAmpUnit unit;
    unit.prepare({.sampleRate = 48000.0, .maximumBlockSize = 100, .numChannels = 1});
    for (int i = 0; i <= ModernHighGainAmpUnit::master; ++i) {
        unit.setParameter(i, 10.0F);
    }

    const auto loud = playTone(unit, {.frequency = 220.0, .amplitude = 1.0});
    const auto after = playTone(unit, {.frequency = 220.0, .amplitude = 0.0});

    const auto [lowest, highest] = std::ranges::minmax(loud);
    CHECK(std::max(-lowest, highest) < 1.6F);
    CHECK(std::abs(mean(loud)) < 1e-3);
    CHECK(rootMeanSquare(after) < 1e-5); // It doesn't whistle or hum by itself.
}

TEST_CASE("ModernHighGainAmpUnit sounds the same at all sample rates", "[engine][units][slow]") {
    const double sampleRate = GENERATE(44100.0, 96000.0);
    CAPTURE(sampleRate);
    Tone otherNote = hardNote;
    otherNote.sampleRate = sampleRate;

    CHECK_THAT(distortionAtGain(6.0F, otherNote), WithinAbs(distortionAtGain(6.0F), 0.003));
    for (const double frequency : {100.0, 1000.0, 10000.0}) {
        CAPTURE(frequency);
        CHECK_THAT(gainDb({}, frequency, sampleRate), WithinAbs(gainDb({}, frequency), 0.2));
    }
}

TEST_CASE("ModernHighGainAmpUnit knobs move without clicks", "[engine][units]") {
    const int parameter = GENERATE(0, 1, 2, 3, 4, 5, 6);
    CAPTURE(parameter);
    // Quiet, because the harmonics of a distorted note would hide a click.
    constexpr Tone tone{.frequency = 110.0, .amplitude = 1e-4};
    ModernHighGainAmpUnit unit;
    unit.prepare({.sampleRate = tone.sampleRate, .maximumBlockSize = 6000, .numChannels = 1});

    const auto output = playToneWithKnobJumps(unit, tone, parameter, 1.0F, 6.0F);

    CHECK(clickLevel(output, tone.sampleRate) < 0.01 * rootMeanSquare(output));
}
