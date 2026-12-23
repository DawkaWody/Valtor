#include "engine/units/eq/ParametricEqUnit.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace valtor::engine;
using namespace valtor::tests;
using Catch::Matchers::WithinAbs;

namespace {

void prepare(ParametricEqUnit& unit, double sampleRate) {
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 2}
    );
}

/// Plays a sine and returns how much louder it became.
double gainDbAt(ParametricEqUnit& unit, float frequency, double sampleRate) {
    TestAudio audio{1, static_cast<int>(sampleRate)};
    audio.fillWithSine(frequency, 0.1F, sampleRate);
    const double before = rmsDb(section(audio.channel(0), 0.5, 1.0, sampleRate));
    unit.reset();
    playInBlocks(unit, audio);
    return rmsDb(section(audio.channel(0), 0.5, 1.0, sampleRate)) - before;
}

} // namespace

TEST_CASE("ParametricEqUnit is transparent by default", "[engine][units]") {
    ParametricEqUnit unit;
    prepare(unit, 48000.0);
    TestAudio audio{2, 4800};
    audio.fillWithSine(440.0F, 0.5F, 48000.0);
    const auto original = audio.channel(0);

    playInBlocks(unit, audio);

    float largestDifference = 0.0F;
    for (std::size_t i = 0; i < original.size(); ++i) {
        largestDifference =
            std::max(largestDifference, std::abs(audio.channel(1)[i] - original[i]));
    }
    CHECK(largestDifference < 1e-6F);
}

TEST_CASE("ParametricEqUnit shelves move only their end of the range", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    CAPTURE(sampleRate);
    ParametricEqUnit unit;
    prepare(unit, sampleRate);
    unit.setParameter(ParametricEqUnit::lowGain, 9.0F);
    unit.setParameter(ParametricEqUnit::highGain, -12.0F);

    CHECK_THAT(gainDbAt(unit, 20.0F, sampleRate), WithinAbs(9.0, 0.2));
    CHECK_THAT(gainDbAt(unit, 100.0F, sampleRate), WithinAbs(4.5, 0.2));
    CHECK_THAT(gainDbAt(unit, 700.0F, sampleRate), WithinAbs(0.0, 0.2));
    CHECK_THAT(gainDbAt(unit, 5000.0F, sampleRate), WithinAbs(-6.0, 0.2));
    CHECK_THAT(gainDbAt(unit, 18000.0F, sampleRate), WithinAbs(-12.0, 0.3));
}

TEST_CASE("ParametricEqUnit bands follow frequency, gain and Q", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    ParametricEqUnit unit;
    prepare(unit, sampleRate);
    unit.setParameter(ParametricEqUnit::lowMidFrequency, 300.0F);
    unit.setParameter(ParametricEqUnit::lowMidGain, -10.0F);
    unit.setParameter(ParametricEqUnit::lowMidQ, 8.0F);
    unit.setParameter(ParametricEqUnit::highMidFrequency, 3000.0F);
    unit.setParameter(ParametricEqUnit::highMidGain, 6.0F);
    unit.setParameter(ParametricEqUnit::highMidQ, 0.5F);

    CHECK_THAT(gainDbAt(unit, 300.0F, sampleRate), WithinAbs(-10.0, 0.3));
    CHECK_THAT(gainDbAt(unit, 3000.0F, sampleRate), WithinAbs(6.0, 0.2));
    // The narrow band has ended an octave away, while the wide one has not.
    CHECK_THAT(gainDbAt(unit, 150.0F, sampleRate), WithinAbs(0.0, 0.3));
    CHECK(gainDbAt(unit, 6000.0F, sampleRate) > 2.0);
}

TEST_CASE("ParametricEqUnit has no zipper noise when knobs move fast", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    const int gainKnob = GENERATE(
        static_cast<int>(ParametricEqUnit::lowGain),
        static_cast<int>(ParametricEqUnit::lowMidGain),
        static_cast<int>(ParametricEqUnit::highMidGain),
        static_cast<int>(ParametricEqUnit::highGain)
    );
    CAPTURE(gainKnob);
    ParametricEqUnit unit;
    prepare(unit, sampleRate);
    TestAudio audio{1, 48000};
    audio.fillWithSine(200.0F, 0.1F, sampleRate);

    playInBlocks(unit, audio, [&unit, gainKnob](int start) {
        const bool isUp = (start / 4096) % 2 == 0;
        unit.setParameter(gainKnob, isUp ? 15.0F : -15.0F);
        unit.setParameter(ParametricEqUnit::lowMidFrequency, isUp ? 2000.0F : 80.0F);
        unit.setParameter(ParametricEqUnit::highMidFrequency, isUp ? 8000.0F : 400.0F);
    });

    // 50 dB below the sine. Filters that jump every 16 samples exceed this ten times.
    CHECK(peakAbove(audio.channel(0), 2000.0, sampleRate) < 3e-4F);
}

TEST_CASE("ParametricEqUnit continues smoothly when mono becomes stereo", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    ParametricEqUnit unit;
    unit.setParameter(ParametricEqUnit::lowGain, 15.0F);
    prepare(unit, sampleRate);
    TestAudio mono{1, 4800};
    mono.fillWithSine(100.0F, 0.1F, sampleRate); // Ends after ten whole waves.
    TestAudio stereo{2, 4800};
    stereo.fillWithSine(100.0F, 0.1F, sampleRate);

    playInBlocks(unit, mono);
    playInBlocks(unit, stereo);

    CHECK(stereo.channel(0) == stereo.channel(1));
}
