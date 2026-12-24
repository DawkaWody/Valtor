#include "engine/units/delay/DigitalDelayUnit.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <numeric>

using namespace valtor::engine;
using namespace valtor::tests;
using Catch::Matchers::WithinAbs;

namespace {

struct Settings {
    float timeMs = 100.0F;
    float feedback = 50.0F;
    float tone = 16000.0F;
    float mix = 50.0F;
};

void prepare(DigitalDelayUnit& unit, const Settings& settings, double sampleRate = 48000.0) {
    unit.setParameter(DigitalDelayUnit::time, settings.timeMs);
    unit.setParameter(DigitalDelayUnit::feedback, settings.feedback);
    unit.setParameter(DigitalDelayUnit::tone, settings.tone);
    unit.setParameter(DigitalDelayUnit::mix, settings.mix);
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 2}
    );
}

/// The sum of an echo's samples, which its tone filter doesn't change.
double echoSum(const std::vector<float>& samples, int start) {
    const auto begin = samples.begin() + start;
    return std::accumulate(begin, begin + 200, 0.0);
}

} // namespace

TEST_CASE("DigitalDelayUnit repeats at the exact time with the set decay", "[engine][units]") {
    const int sampleRate = GENERATE(44100, 48000, 96000);
    CAPTURE(sampleRate);
    DigitalDelayUnit unit;
    prepare(unit, {}, sampleRate);
    TestAudio audio{1, sampleRate / 2};
    audio.channel(0)[0] = 1.0F;

    playInBlocks(unit, audio);

    const auto& samples = audio.channel(0);
    const int delay = sampleRate / 10;
    CHECK(samples[0] == 1.0F);
    CHECK(samples[static_cast<std::size_t>(delay - 1)] == 0.0F);
    CHECK(samples[static_cast<std::size_t>(delay)] > 0.5F);
    CHECK_THAT(echoSum(samples, delay), WithinAbs(1.0, 0.001));
    CHECK_THAT(echoSum(samples, 2 * delay), WithinAbs(0.5, 0.001));
    CHECK_THAT(echoSum(samples, 3 * delay), WithinAbs(0.25, 0.001));
}

TEST_CASE("DigitalDelayUnit makes each repeat darker", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    DigitalDelayUnit unit;
    prepare(unit, {.timeMs = 200.0F, .feedback = 90.0F, .tone = 2000.0F, .mix = 100.0F});
    TestAudio audio{1, 48000};
    auto& samples = audio.channel(0);
    for (std::size_t i = 0; i < 4800; ++i) {
        samples[i] = i % 8 < 4 ? 0.5F : -0.5F; // A 6 kHz square wave.
    }

    playInBlocks(unit, audio);

    const double first = rmsDb(section(samples, 0.21, 0.29, sampleRate));
    const double second = rmsDb(section(samples, 0.41, 0.49, sampleRate));
    // Feedback alone would lose only 0.9 dB.
    CHECK(second - first < -6.0);
}

TEST_CASE("DigitalDelayUnit never runs away at full feedback", "[engine][units]") {
    constexpr int numSamples = 20 * 48000;
    DigitalDelayUnit unit;
    prepare(unit, {.timeMs = 20.0F, .feedback = 100.0F, .mix = 100.0F});
    // 50 Hz fits the delay exactly, so all repeats add up.
    TestAudio audio{1, numSamples};
    audio.fillWithSine(50.0F, 1.0F, 48000.0);
    std::fill(audio.channel(0).begin() + numSamples / 2, audio.channel(0).end(), 0.0F);

    playInBlocks(unit, audio);

    CHECK(audio.peak() < 10.01F);
    CHECK(audio.channel(0).back() == 0.0F);
}

TEST_CASE("DigitalDelayUnit keeps the dry sound at its level", "[engine][units]") {
    const float mix = GENERATE(0.0F, 25.0F, 50.0F);
    CAPTURE(mix);
    DigitalDelayUnit unit;
    prepare(unit, {.timeMs = 1500.0F, .mix = mix});
    TestAudio audio{2, 24000};
    audio.fillWithSine(440.0F, 0.5F, 48000.0);
    const auto original = audio.channel(0);

    playInBlocks(unit, audio);

    // Nothing has come back yet.
    CHECK(audio.channel(0) == original);
    CHECK(audio.channel(1) == original);
}

TEST_CASE("DigitalDelayUnit is dry at zero mix even with echoes running", "[engine][units]") {
    DigitalDelayUnit unit;
    prepare(unit, {.timeMs = 20.0F, .feedback = 90.0F, .mix = 0.0F});
    TestAudio audio{1, 24000};
    audio.fillWithSine(440.0F, 0.5F, 48000.0);
    const auto original = audio.channel(0);

    playInBlocks(unit, audio);

    CHECK(audio.channel(0) == original);
}

TEST_CASE("DigitalDelayUnit doesn't click when knobs move fast", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    const int knob = GENERATE(
        static_cast<int>(DigitalDelayUnit::time),
        static_cast<int>(DigitalDelayUnit::feedback),
        static_cast<int>(DigitalDelayUnit::tone),
        static_cast<int>(DigitalDelayUnit::mix)
    );
    CAPTURE(knob);
    DigitalDelayUnit unit;
    prepare(unit, {.mix = 100.0F});
    TestAudio audio{1, 2 * 48000};
    audio.fillWithSine(200.0F, 0.5F, sampleRate);
    // Fades in, because a sudden start would be a click of its own.
    for (std::size_t i = 0; i < 9600; ++i) {
        const float progress = static_cast<float>(i) / 9600.0F;
        audio.channel(0)[i] *= progress * progress * (3.0F - 2.0F * progress);
    }

    playInBlocks(unit, audio, [&unit, knob](int start) {
        const auto& range = unit.description().parameters[static_cast<std::size_t>(knob)];
        const float position = static_cast<float>((start / 64 * 7) % 40) / 40.0F;
        unit.setParameter(knob, std::lerp(range.minimum, range.maximum, position));
    });

    // Over 50 dB below the sine. A jump between echoes would be near its level.
    CHECK(peakAbove(audio.channel(0), 2000.0, sampleRate) < 1.5e-3F);
}

TEST_CASE("DigitalDelayUnit doesn't bend the pitch when the time changes", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    DigitalDelayUnit unit;
    prepare(unit, {.timeMs = 100.0F, .feedback = 0.0F, .mix = 100.0F});
    TestAudio audio{1, 48000};
    // Both times are whole numbers of waves, so the echoes match exactly.
    audio.fillWithSine(200.0F, 0.5F, sampleRate);
    const auto original = audio.channel(0);

    playInBlocks(unit, audio, [&unit](int start) {
        unit.setParameter(DigitalDelayUnit::time, start < 24000 ? 100.0F : 300.0F);
    });

    const double before = rmsDb(section(audio.channel(0), 0.3, 0.49, sampleRate));
    const double during = rmsDb(section(audio.channel(0), 0.5, 0.53, sampleRate));
    CHECK_THAT(during, WithinAbs(before, 0.1));
}

TEST_CASE("DigitalDelayUnit keeps its echoes when mono becomes stereo", "[engine][units]") {
    DigitalDelayUnit unit;
    prepare(unit, {.timeMs = 100.0F, .mix = 100.0F});
    TestAudio mono{1, 2400, 0.5F};
    TestAudio stereo{2, 9600};

    playInBlocks(unit, mono);
    playInBlocks(unit, stereo);

    CHECK(stereo.peak() > 0.4F);
    CHECK(stereo.channel(0) == stereo.channel(1));
}

TEST_CASE("DigitalDelayUnit drops old echoes when reset without allocating", "[engine][units]") {
    DigitalDelayUnit unit;
    prepare(unit, {});
    TestAudio loud{2, 9600, 0.5F};
    TestAudio silent{2, 9600};
    playInBlocks(unit, loud);

    const AllocationGuard guard;
    unit.reset();
    playInBlocks(unit, silent);
    const int allocations = guard.allocationCount();

    CHECK(allocations == 0);
    CHECK(silent.peak() == 0.0F);
}
