#include "engine/units/modulation/OpticalTremoloUnit.h"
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

namespace {

constexpr int seconds = 4;

/// The gain over time, because the input is always 1.
std::vector<double> gainCurve(float speed, float intensity, double sampleRate = 48000.0) {
    OpticalTremoloUnit unit;
    unit.setParameter(OpticalTremoloUnit::speed, speed);
    unit.setParameter(OpticalTremoloUnit::intensity, intensity);
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 1}
    );
    TestAudio audio{1, seconds * static_cast<int>(sampleRate), 1.0F};
    playInBlocks(unit, audio);
    return {audio.channel(0).begin(), audio.channel(0).end()};
}

} // namespace

TEST_CASE("OpticalTremoloUnit pulses at the set speed", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    const float speed = GENERATE(1.0F, 4.0F, 10.0F);
    CAPTURE(sampleRate, speed);

    const auto gains = gainCurve(speed, 80.0F, sampleRate);

    const auto [lowest, highest] = std::ranges::minmax(gains);
    const int pulses = risesThrough(gains, lowest + 0.25 * (highest - lowest), 0.05);
    CHECK(pulses == static_cast<int>(speed) * seconds);
}

TEST_CASE("OpticalTremoloUnit intensity sets how far the volume drops", "[engine][units]") {
    const auto dropDb = [](float intensity) {
        const auto [lowest, highest] = std::ranges::minmax(gainCurve(4.0F, intensity));
        return decibels(lowest / highest);
    };

    CHECK_THAT(dropDb(0.0F), WithinAbs(0.0, 1e-4));
    CHECK_THAT(dropDb(60.0F), WithinAbs(-7.0, 0.3));
    CHECK_THAT(dropDb(100.0F), WithinAbs(-21.9, 0.5));
}

TEST_CASE("OpticalTremoloUnit is loud longer than quiet, with hard edges", "[engine][units]") {
    const auto gains = gainCurve(4.0F, 80.0F);

    const auto [lowest, highest] = std::ranges::minmax(gains);
    const double range = highest - lowest;
    const auto shareBetween = [&gains](double from, double to) {
        const auto count = std::ranges::count_if(gains, [from, to](double gain) {
            return gain >= from && gain <= to;
        });
        return static_cast<double>(count) / static_cast<double>(gains.size());
    };
    CHECK(shareBetween(lowest + 0.5 * range, highest) > 0.5);
    // A sine wave spends 41% of its time in this middle part, a triangle wave 60%.
    CHECK(shareBetween(lowest + 0.2 * range, highest - 0.2 * range) < 0.25);
}

TEST_CASE("OpticalTremoloUnit starts at full volume", "[engine][units]") {
    const auto gains = gainCurve(4.0F, 100.0F);

    CHECK(gains.front() > 0.99 * std::ranges::max(gains));
}

TEST_CASE("OpticalTremoloUnit is about as loud as the bypassed sound", "[engine][units]") {
    const float speed = GENERATE(1.0F, 4.5F, 10.0F);
    const float intensity = GENERATE(30.0F, 60.0F, 80.0F);
    CAPTURE(speed, intensity);

    const auto gains = gainCurve(speed, intensity);

    std::vector<float> samples;
    samples.reserve(gains.size());
    for (const double gain : gains) {
        samples.push_back(static_cast<float>(gain));
    }
    CHECK_THAT(rmsDb(samples), WithinAbs(0.0, 1.0));
}

TEST_CASE("OpticalTremoloUnit doesn't click when knobs jump", "[engine][units]") {
    const int knob = GENERATE(range(0, 2));
    CAPTURE(knob);
    OpticalTremoloUnit unit;

    CHECK(clicksOfKnob(unit, knob) < 5e-4F);
}

TEST_CASE("OpticalTremoloUnit sounds the same with every block size", "[engine][units]") {
    auto audio = whiteNoise(2, 48000, 0.5F);

    CHECK(differenceBetweenBlockSizes<OpticalTremoloUnit>(audio) < 1e-6F);
}
