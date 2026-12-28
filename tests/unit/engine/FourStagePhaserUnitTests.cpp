#include "engine/units/modulation/FourStagePhaserUnit.h"
#include "tests/support/FrequencyResponse.h"
#include "tests/support/ModulationAnalysis.h"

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
    float rate = 2.0F;
    float depth = 0.0F; // The notches stand still in the middle of their range.
    float resonance = 0.0F;
};

void prepare(FourStagePhaserUnit& unit, const Settings& settings, double sampleRate = 48000.0) {
    unit.setParameter(FourStagePhaserUnit::rate, settings.rate);
    unit.setParameter(FourStagePhaserUnit::depth, settings.depth);
    unit.setParameter(FourStagePhaserUnit::resonance, settings.resonance);
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 2}
    );
}

std::vector<float> impulseResponse(const Settings& settings, double sampleRate = 48000.0) {
    FourStagePhaserUnit unit;
    prepare(unit, settings, sampleRate);
    TestAudio audio{1, static_cast<int>(sampleRate * 0.2)};
    audio.channel(0)[0] = 1.0F;
    playInBlocks(unit, audio);
    return audio.channel(0);
}

/// The frequency with the lowest gain between two others.
double deepestFrequency(const std::vector<float>& response, double from, double to, double rate) {
    double deepest = from;
    double lowestDb = 1000.0;
    double frequency = from;
    while (frequency < to) {
        const double gainDb = responseDb(response, frequency, rate);
        if (gainDb < lowestDb) {
            lowestDb = gainDb;
            deepest = frequency;
        }
        frequency *= 1.002;
    }
    return deepest;
}

/// How often a tone almost disappears in four seconds, because a notch passes it.
int countDips(const Settings& settings, float frequency) {
    constexpr double sampleRate = 48000.0;
    constexpr std::size_t windowSize = 480;
    FourStagePhaserUnit unit;
    prepare(unit, settings);
    TestAudio audio{1, 4 * 48000};
    audio.fillWithSine(frequency, 0.5F, sampleRate);
    playInBlocks(unit, audio);

    std::vector<double> depthsDb;
    const std::span samples{audio.channel(0)};
    for (std::size_t start = 0; start + windowSize <= samples.size(); start += windowSize) {
        depthsDb.push_back(-rmsDb(samples.subspan(start, windowSize)));
    }
    return risesThrough(depthsDb, 20.0, 3.0);
}

} // namespace

TEST_CASE("FourStagePhaserUnit has two deep notches", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    const float resonance = GENERATE(0.0F, 100.0F);
    CAPTURE(sampleRate, resonance);

    const auto response = impulseResponse({.resonance = resonance}, sampleRate);

    // Where four equal stages turn the phase by one half and one and a half cycles:
    // 750 Hz times the tangents of 22.5 and 67.5 degrees.
    const double lower = deepestFrequency(response, 100.0, 750.0, sampleRate);
    const double upper = deepestFrequency(response, 750.0, 5000.0, sampleRate);
    CHECK_THAT(lower, WithinRel(310.7, 0.01));
    CHECK_THAT(upper, WithinRel(1810.7, 0.01));
    const double between = responseDb(response, 750.0, sampleRate);
    CHECK(responseDb(response, lower, sampleRate) < between - 35.0);
    CHECK(responseDb(response, upper, sampleRate) < between - 35.0);
}

TEST_CASE("FourStagePhaserUnit moves its notches at the set rate", "[engine][units]") {
    // The lower notch passes this tone once upwards and once downwards per cycle.
    CHECK(countDips({.rate = 1.0F, .depth = 100.0F}, 310.0F) == 8);
    CHECK(countDips({.rate = 2.0F, .depth = 100.0F}, 310.0F) == 16);
}

TEST_CASE("FourStagePhaserUnit moves its notches further with more depth", "[engine][units]") {
    // The lower notch goes down to 96 Hz at full depth, and to 219 Hz at 30%.
    CHECK(countDips({.rate = 1.0F, .depth = 100.0F}, 150.0F) == 8);
    CHECK(countDips({.rate = 1.0F, .depth = 30.0F}, 150.0F) == 0);
}

TEST_CASE("FourStagePhaserUnit resonance sharpens the peak between notches", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    const auto plain = impulseResponse({.resonance = 0.0F});
    const auto resonant = impulseResponse({.resonance = 100.0F});

    const auto prominence = [](const std::vector<float>& response) {
        return responseDb(response, 750.0, sampleRate) - responseDb(response, 450.0, sampleRate);
    };

    CHECK(prominence(resonant) > prominence(plain) + 3.0);
    // Low notes don't boom.
    CHECK(responseDb(resonant, 60.0, sampleRate) < 3.5);
}

TEST_CASE("FourStagePhaserUnit is about as loud as the bypassed sound", "[engine][units]") {
    const float resonance = GENERATE(0.0F, 30.0F, 100.0F);
    CAPTURE(resonance);
    FourStagePhaserUnit unit;
    prepare(unit, {.rate = 0.5F, .depth = 75.0F, .resonance = resonance});
    auto audio = guitarNoise(2, 2 * 48000, 0.2F);
    const double before = rmsDb(audio.channel(0));

    playInBlocks(unit, audio);

    CHECK_THAT(rmsDb(audio.channel(0)) - before, WithinAbs(0.0, 1.5));
    CHECK(audio.channel(0) == audio.channel(1));
}

TEST_CASE("FourStagePhaserUnit stays bounded at the fastest sweep", "[engine][units]") {
    FourStagePhaserUnit unit;
    prepare(unit, {.rate = 5.0F, .depth = 100.0F, .resonance = 100.0F});
    auto audio = whiteNoise(1, 4 * 48000, 0.2F);
    std::ranges::fill(std::span{audio.channel(0)}.subspan(std::size_t{3} * 48000), 0.0F);

    playInBlocks(unit, audio);

    CHECK(audio.peak() < 1.5F);
    CHECK(std::abs(audio.channel(0).back()) < 1e-9F);
}

TEST_CASE("FourStagePhaserUnit doesn't click when knobs jump", "[engine][units]") {
    const int knob = GENERATE(range(0, 3));
    CAPTURE(knob);
    FourStagePhaserUnit unit;

    CHECK(clicksOfKnob(unit, knob) < 5e-4F);
}

TEST_CASE("FourStagePhaserUnit sounds the same with every block size", "[engine][units]") {
    auto audio = whiteNoise(2, 48000, 0.5F);

    CHECK(differenceBetweenBlockSizes<FourStagePhaserUnit>(audio) < 1e-6F);
}
