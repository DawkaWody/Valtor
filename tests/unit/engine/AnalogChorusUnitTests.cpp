#include "engine/units/modulation/AnalogChorusUnit.h"
#include "tests/support/ModulationAnalysis.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <functional>

using namespace valtor::engine;
using namespace valtor::tests;
using Catch::Matchers::WithinAbs;

namespace {

struct Settings {
    float rate = 1.0F;
    float depth = 100.0F;
    float mix = 100.0F;
};

void prepare(AnalogChorusUnit& unit, const Settings& settings, double sampleRate = 48000.0) {
    unit.setParameter(AnalogChorusUnit::rate, settings.rate);
    unit.setParameter(AnalogChorusUnit::depth, settings.depth);
    unit.setParameter(AnalogChorusUnit::mix, settings.mix);
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 2}
    );
}

constexpr double toneFrequency = 1000.0;

/// How late each wave of the test tone is, in ms, apart from a constant.
std::vector<double> delayCurveMs(const std::vector<float>& tone, double sampleRate) {
    constexpr double settleSeconds = 0.1;
    const double seconds = static_cast<double>(tone.size()) / sampleRate;
    auto curve = risingCrossings(section(tone, settleSeconds, seconds, sampleRate));
    for (std::size_t wave = 0; wave < curve.size(); ++wave) {
        curve[wave] =
            1000.0 * (curve[wave] / sampleRate - static_cast<double>(wave) / toneFrequency);
    }
    return curve;
}

} // namespace

TEST_CASE("AnalogChorusUnit sweeps its delay by the set rate and depth", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    const float depth = GENERATE(50.0F, 100.0F);
    CAPTURE(sampleRate, depth);
    AnalogChorusUnit unit;
    prepare(unit, {.rate = 2.0F, .depth = depth}, sampleRate);
    TestAudio audio{1, static_cast<int>(4.0 * sampleRate)};
    audio.fillWithSine(toneFrequency, 0.5F, sampleRate);

    playInBlocks(unit, audio);

    const auto curve = delayCurveMs(audio.channel(0), sampleRate);
    const auto [lowest, highest] = std::ranges::minmax(curve);
    CHECK_THAT(highest - lowest, WithinAbs(5.0 * depth / 100.0, 0.05));
    CHECK(risesThrough(curve, lowest + 0.25 * (highest - lowest), 0.1) == 8);
}

TEST_CASE("AnalogChorusUnit bends the two sides against each other", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    AnalogChorusUnit unit;
    prepare(unit, {});
    TestAudio audio{2, 2 * 48000};
    audio.fillWithSine(toneFrequency, 0.5F, sampleRate);

    playInBlocks(unit, audio);

    const auto left = delayCurveMs(audio.channel(0), sampleRate);
    const auto right = delayCurveMs(audio.channel(1), sampleRate);
    std::vector<double> sums(std::min(left.size(), right.size()));
    std::transform(
        left.begin(), left.begin() + std::ssize(sums), right.begin(), sums.begin(), std::plus<>{}
    );
    const auto [lowest, highest] = std::ranges::minmax(sums);
    // Each side alone moves by 5 ms.
    CHECK(highest - lowest < 0.2);
}

TEST_CASE("AnalogChorusUnit doesn't delay the clean sound", "[engine][units]") {
    AnalogChorusUnit unit;
    prepare(unit, {.mix = 50.0F});
    TestAudio audio{1, 480};
    audio.channel(0)[0] = 1.0F;

    playInBlocks(unit, audio);

    const auto& samples = audio.channel(0);
    CHECK(unit.latencySamples() == 0);
    CHECK_THAT(samples[0], WithinAbs(0.707, 0.001));
    // The copy follows after about 5 ms.
    CHECK(std::ranges::all_of(section(samples, 0.0005, 0.004, 48000.0), [](float sample) {
        return std::abs(sample) < 1e-4F;
    }));
    CHECK(std::ranges::max(section(samples, 0.004, 0.006, 48000.0)) > 0.05F);
}

TEST_CASE("AnalogChorusUnit passes the clean sound unchanged at zero mix", "[engine][units]") {
    AnalogChorusUnit unit;
    prepare(unit, {.mix = 0.0F});
    auto audio = whiteNoise(2, 9600, 0.5F);
    const auto original = audio.channel(0);

    playInBlocks(unit, audio);

    CHECK(audio.channel(0) == original);
    CHECK(audio.channel(1) == original);
}

TEST_CASE("AnalogChorusUnit is about as loud as the bypassed sound", "[engine][units]") {
    AnalogChorusUnit unit;
    unit.prepare({.sampleRate = 48000.0, .maximumBlockSize = playbackBlockSize, .numChannels = 2});
    auto audio = guitarNoise(2, 2 * 48000, 0.5F);
    const double before = rmsDb(audio.channel(0));

    playInBlocks(unit, audio);

    CHECK_THAT(rmsDb(audio.channel(0)) - before, WithinAbs(0.0, 1.0));
    CHECK_THAT(rmsDb(audio.channel(1)) - before, WithinAbs(0.0, 1.0));
}

TEST_CASE("AnalogChorusUnit has its copy ready when mono becomes stereo", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    AnalogChorusUnit unit;
    prepare(unit, {});
    TestAudio mono{1, 24000};
    mono.fillWithSine(100.0F, 0.5F, sampleRate); // Ends after 50 whole waves.
    TestAudio stereo{2, 24000};
    stereo.fillWithSine(100.0F, 0.5F, sampleRate);

    playInBlocks(unit, mono);
    playInBlocks(unit, stereo);

    const auto start = section(stereo.channel(1), 0.0, 0.02, sampleRate);
    const auto later = section(stereo.channel(1), 0.2, 0.22, sampleRate);
    CHECK_THAT(rmsDb(start) - rmsDb(later), WithinAbs(0.0, 0.5));
}

TEST_CASE("AnalogChorusUnit doesn't click when knobs jump", "[engine][units]") {
    const int knob = GENERATE(range(0, 3));
    CAPTURE(knob);
    AnalogChorusUnit unit;

    CHECK(clicksOfKnob(unit, knob) < 5e-4F);
}

TEST_CASE("AnalogChorusUnit sounds the same with every block size", "[engine][units]") {
    auto audio = whiteNoise(2, 48000, 0.5F);

    CHECK(differenceBetweenBlockSizes<AnalogChorusUnit>(audio) < 1e-6F);
}
