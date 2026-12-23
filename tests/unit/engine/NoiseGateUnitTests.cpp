#include "engine/dsp/Decibels.h"
#include "engine/units/dynamics/NoiseGateUnit.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace valtor::engine;
using namespace valtor::tests;
using Catch::Matchers::WithinAbs;

namespace {

constexpr int oneSecond = 48000;
constexpr double sampleRate = oneSecond;

void prepare(NoiseGateUnit& unit, float thresholdDb, float releaseMs) {
    unit.setParameter(NoiseGateUnit::threshold, thresholdDb);
    unit.setParameter(NoiseGateUnit::release, releaseMs);
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 2}
    );
}

} // namespace

TEST_CASE("NoiseGateUnit passes loud sound unchanged and silences quiet sound", "[engine][units]") {
    NoiseGateUnit unit;
    prepare(unit, -40.0F, 50.0F);
    TestAudio loud{1, oneSecond};
    loud.fillWithSine(110.0F, decibelsToGain(-37.0F), sampleRate);
    TestAudio quiet{1, oneSecond};
    quiet.fillWithSine(110.0F, decibelsToGain(-49.0F), sampleRate);
    const auto original = loud.channel(0);

    playInBlocks(unit, loud);
    playInBlocks(unit, quiet);

    CHECK(loud.channel(0).back() == original.back());
    CHECK_THAT(
        rmsDb(section(loud.channel(0), 0.5, 1.0, sampleRate)),
        WithinAbs(rmsDb(section(original, 0.5, 1.0, sampleRate)), 0.001)
    );
    CHECK(quiet.channel(0).back() == 0.0F);
}

TEST_CASE("NoiseGateUnit keeps the pick attack", "[engine][units]") {
    NoiseGateUnit unit;
    prepare(unit, -50.0F, 100.0F);
    TestAudio audio{1, oneSecond / 10};
    audio.fillWithSine(200.0F, 0.5F, sampleRate);
    const auto original = audio.channel(0);

    playInBlocks(unit, audio);

    // The first quarter wave, 1.25 ms long, already gets through at over 80%.
    CHECK(audio.channel(0)[60] > 0.8F * original[60]);
    CHECK(audio.channel(0)[280] > 0.99F * original[280]);
}

TEST_CASE("NoiseGateUnit opens and closes once on a fading note", "[engine][units]") {
    const float frequency = GENERATE(31.0F, 82.0F, 330.0F);
    CAPTURE(frequency);
    NoiseGateUnit unit;
    prepare(unit, -40.0F, 10.0F);
    TestAudio audio{1, 4 * oneSecond};
    audio.fillWithSine(frequency, 0.5F, sampleRate);
    auto& samples = audio.channel(0);
    for (std::size_t i = 0; i < samples.size(); ++i) {
        // Falls by 20 dB per second, with hiss at -52 dB on top.
        samples[i] *= std::pow(10.0F, -static_cast<float>(i) / oneSecond);
        samples[i] += i % 2 == 0 ? 0.0025F : -0.0025F;
    }

    playInBlocks(unit, audio);

    int changes = 0;
    bool wasOpen = false;
    for (int block = 0; block + 480 <= 4 * oneSecond; block += 480) {
        const std::span part{samples.data() + block, 480};
        const bool isOpen = std::ranges::any_of(part, [](float value) { return value != 0.0F; });
        changes += isOpen != wasOpen ? 1 : 0;
        wasOpen = isOpen;
    }
    CHECK(changes == 2);
    CHECK_FALSE(wasOpen);
}

TEST_CASE("NoiseGateUnit closes smoothly in the release time", "[engine][units]") {
    NoiseGateUnit unit;
    prepare(unit, -20.0F, 200.0F);
    TestAudio audio{1, oneSecond};
    audio.fillWithSine(1000.0F, 0.5F, sampleRate);
    auto& samples = audio.channel(0);
    // Continues at -34 dB, which is below the closing level.
    for (std::size_t i = oneSecond / 2; i < samples.size(); ++i) {
        samples[i] *= 0.04F;
    }

    playInBlocks(unit, audio);

    // 50 ms of hold, then 60 dB in 200 ms.
    const double held = rmsDb(section(samples, 0.52, 0.54, sampleRate));
    const double halfway = rmsDb(section(samples, 0.645, 0.655, sampleRate));
    const double closed = rmsDb(section(samples, 0.745, 0.755, sampleRate));
    CHECK_THAT(halfway - held, WithinAbs(-30.0, 2.0));
    CHECK_THAT(closed - held, WithinAbs(-60.0, 2.0));
}

TEST_CASE("NoiseGateUnit opens both channels when one is loud", "[engine][units]") {
    NoiseGateUnit unit;
    prepare(unit, -40.0F, 50.0F);
    TestAudio audio{2, oneSecond / 2};
    audio.fillWithSine(110.0F, 0.001F, sampleRate);
    const auto quiet = audio.channel(0);
    for (float& sample : audio.channel(1)) {
        sample *= 500.0F;
    }

    playInBlocks(unit, audio);

    CHECK(audio.channel(0).back() == quiet.back());
}

TEST_CASE("NoiseGateUnit ignores the constant offset of an audio interface", "[engine][units]") {
    NoiseGateUnit unit;
    prepare(unit, -50.0F, 10.0F);
    TestAudio audio{1, oneSecond, 0.02F};

    playInBlocks(unit, audio);

    CHECK(audio.channel(0).back() == 0.0F);
}
