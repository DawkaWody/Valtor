#include "engine/core/UnitSlot.h"
#include "engine/dsp/Decibels.h"
#include "engine/units/dynamics/PedalCompressorUnit.h"
#include "tests/support/ModulationAnalysis.h"
#include "tests/support/ToneAnalysis.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>

using namespace valtor::engine;
using namespace valtor::tests;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

struct Settings {
    float sustain = 5.0F;
    float attackMs = 8.0F;
};

void prepare(PedalCompressorUnit& unit, const Settings& settings, double sampleRate = 48000.0) {
    unit.setParameter(PedalCompressorUnit::sustain, settings.sustain);
    unit.setParameter(PedalCompressorUnit::attack, settings.attackMs);
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 2}
    );
}

/// The gain that a steady tone settles at.
double settledGainDb(float inputPeakDb, float sustain) {
    constexpr double sampleRate = 48000.0;
    PedalCompressorUnit unit;
    prepare(unit, {.sustain = sustain});
    TestAudio audio{1, 2 * 48000};
    audio.fillWithSine(1000.0F, decibelsToGain(inputPeakDb), sampleRate);
    const auto original = audio.channel(0);
    playInBlocks(unit, audio);
    return rmsDb(section(audio.channel(0), 1.5, 2.0, sampleRate)) -
           rmsDb(section(original, 1.5, 2.0, sampleRate));
}

/// Plays one second at each of two levels. Returns the time after the change at
/// which 63% of the change of gain in decibels is done.
double settlingSeconds(float firstDb, float secondDb, float attackMs, double sampleRate = 48000.0) {
    PedalCompressorUnit unit;
    prepare(unit, {.attackMs = attackMs}, sampleRate);
    const auto change = static_cast<std::size_t>(sampleRate);
    TestAudio audio{1, static_cast<int>(2 * change)};
    audio.fillWithSine(3000.0F, 1.0F, sampleRate);
    // The second channel shows the gain without the tone. It is too quiet to matter.
    TestAudio both{2, static_cast<int>(2 * change)};
    constexpr float probe = 1e-3F;
    for (std::size_t i = 0; i < 2 * change; ++i) {
        const float level = decibelsToGain(i < change ? firstDb : secondDb);
        both.channel(0)[i] = level * audio.channel(0)[i];
        both.channel(1)[i] = probe;
    }

    playInBlocks(unit, both);

    const auto gainDb = [&both](std::size_t i) {
        return gainToDecibels(both.channel(1)[i] / probe);
    };
    const float before = gainDb(change - 1);
    const float after = gainDb(2 * change - 1);
    std::size_t position = change;
    while (std::abs(gainDb(position) - before) < 0.632F * std::abs(after - before)) {
        ++position;
    }
    return static_cast<double>(position - change) / sampleRate;
}

} // namespace

TEST_CASE("PedalCompressorUnit turns 8 dB more input into 1 dB more output", "[engine][units]") {
    const double quieter = settledGainDb(-18.0F, 5.0F);
    const double louder = settledGainDb(-2.0F, 5.0F);

    CHECK_THAT(16.0 + louder - quieter, WithinAbs(2.0, 0.2));
}

TEST_CASE("PedalCompressorUnit lifts quiet notes more with more sustain", "[engine][units]") {
    CHECK_THAT(settledGainDb(-45.0F, 0.0F), WithinAbs(0.6, 0.3));
    CHECK_THAT(settledGainDb(-45.0F, 5.0F), WithinAbs(9.6, 0.3));
    CHECK_THAT(settledGainDb(-50.0F, 10.0F), WithinAbs(21.0, 0.3));
}

TEST_CASE("PedalCompressorUnit keeps the loudness of normal playing", "[engine][units]") {
    const float sustain = GENERATE(0.0F, 2.5F, 5.0F, 7.5F, 10.0F);
    CAPTURE(sustain);

    CHECK_THAT(settledGainDb(-16.0F, sustain), WithinAbs(0.0, 0.2));
}

TEST_CASE("PedalCompressorUnit doesn't lift hiss", "[engine][units]") {
    PedalCompressorUnit unit;
    prepare(unit, {.sustain = 10.0F});
    auto audio = whiteNoise(1, 2 * 48000, decibelsToGain(-71.0F));
    const double before = rmsDb(section(audio.channel(0), 1.0, 2.0, 48000.0));

    playInBlocks(unit, audio);

    const double after = rmsDb(section(audio.channel(0), 1.0, 2.0, 48000.0));
    CHECK_THAT(after - before, WithinAbs(0.0, 0.1));
}

TEST_CASE("PedalCompressorUnit reacts in the set attack time", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    const float attackMs = GENERATE(3.0F, 8.0F, 50.0F);
    CAPTURE(sampleRate, attackMs);

    const double measured = settlingSeconds(-30.0F, -6.0F, attackMs, sampleRate);

    CHECK_THAT(measured, WithinRel(attackMs * 0.001, 0.15));
}

TEST_CASE("PedalCompressorUnit recovers in about a quarter of a second", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    CAPTURE(sampleRate);

    CHECK_THAT(settlingSeconds(-6.0F, -30.0F, 8.0F, sampleRate), WithinAbs(0.25, 0.05));
}

TEST_CASE("PedalCompressorUnit keeps low notes clean", "[engine][units]") {
    const double frequency = GENERATE(32.0, 82.0, 196.0);
    CAPTURE(frequency);
    PedalCompressorUnit unit;
    prepare(unit, {});

    const Tone tone{.frequency = frequency, .amplitude = 0.25};
    static_cast<void>(playTone(unit, tone)); // Lets the gain settle.
    const auto output = playTone(unit, tone);

    CHECK(totalHarmonicDistortion(output, tone) < 0.01);
}

TEST_CASE("PedalCompressorUnit gives both sides the same gain", "[engine][units]") {
    PedalCompressorUnit unit;
    prepare(unit, {});
    TestAudio audio{2, 48000};
    audio.fillWithSine(200.0F, 0.5F, 48000.0);
    for (float& sample : audio.channel(1)) {
        sample *= 0.1F;
    }

    playInBlocks(unit, audio);

    const double left = rmsDb(section(audio.channel(0), 0.5, 1.0, 48000.0));
    const double right = rmsDb(section(audio.channel(1), 0.5, 1.0, 48000.0));
    CHECK_THAT(left - right, WithinAbs(20.0, 0.01));
}

TEST_CASE("PedalCompressorUnit ignores a constant offset", "[engine][units]") {
    PedalCompressorUnit unit;
    prepare(unit, {.sustain = 10.0F});
    TestAudio audio{1, 2 * 48000, 0.02F};

    playInBlocks(unit, audio);

    CHECK_THAT(audio.channel(0).back(), WithinAbs(0.02, 0.0002));
}

TEST_CASE("PedalCompressorUnit doesn't jump when switched on during a note", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    const float inputDb = GENERATE(-40.0F, -18.0F, -6.0F);
    CAPTURE(inputDb);
    UnitSlot slot{std::make_unique<PedalCompressorUnit>()};
    slot.setBypassed(true);
    slot.prepare({.sampleRate = sampleRate, .maximumBlockSize = 48000, .numChannels = 1});
    TestAudio before{1, 48000};
    TestAudio after{1, 48000};
    before.fillWithSine(100.0F, decibelsToGain(inputDb), sampleRate);
    after.fillWithSine(100.0F, decibelsToGain(inputDb), sampleRate);

    slot.process(before.block());
    slot.setBypassed(false);
    slot.process(after.block());

    // The new gain is reached without going beyond it.
    const double bypassed = rmsDb(before.channel(0));
    const double settled = rmsDb(section(after.channel(0), 0.9, 1.0, sampleRate));
    for (int cycle = 0; cycle < 90; ++cycle) {
        const double now =
            rmsDb(section(after.channel(0), cycle * 0.01, (cycle + 1) * 0.01, sampleRate));
        CHECK(now > std::min(bypassed, settled) - 0.5);
        CHECK(now < std::max(bypassed, settled) + 0.5);
    }
    CHECK(peakAbove(after.channel(0), 5000.0, sampleRate) < 1e-3F);
}

TEST_CASE("PedalCompressorUnit doesn't click when knobs jump", "[engine][units]") {
    const int knob = GENERATE(range(0, 3));
    CAPTURE(knob);
    PedalCompressorUnit unit;

    CHECK(clicksOfKnob(unit, knob) < 5e-4F);
}

TEST_CASE("PedalCompressorUnit sounds the same with every block size", "[engine][units]") {
    auto audio = whiteNoise(2, 48000, 0.5F);

    CHECK(differenceBetweenBlockSizes<PedalCompressorUnit>(audio) < 1e-6F);
}
