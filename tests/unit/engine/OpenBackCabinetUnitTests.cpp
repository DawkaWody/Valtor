#include "engine/core/UnitSlot.h"
#include "engine/units/cabinet/OpenBackCabinetUnit.h"
#include "tests/support/FrequencyResponse.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TestAudio.h"
#include "tests/support/WavBuilder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>

using Catch::Matchers::WithinAbs;
using valtor::engine::OpenBackCabinetUnit;
using valtor::engine::ProcessSpec;
using valtor::engine::Unit;
using valtor::engine::UnitSlot;
using valtor::tests::responseDb;
using valtor::tests::TemporaryFolder;
using valtor::tests::TestAudio;
using valtor::tests::WavBuilder;

namespace {

constexpr double sessionRate = 48000.0;

ProcessSpec specFor(double sampleRate) {
    return {
        .sampleRate = sampleRate,
        .maximumBlockSize = static_cast<int>(sampleRate / 10.0),
        .numChannels = 1
    };
}

/// Plays one click through a unit or slot and returns what comes out.
template <typename Player>
std::vector<float> clickThrough(Player& player, double sampleRate = sessionRate) {
    TestAudio audio{1, specFor(sampleRate).maximumBlockSize};
    audio.channel(0).front() = 1.0F;
    player.process(audio.block());
    return audio.channel(0);
}

/// An impulse response that only changes the sound's polarity.
void writeInvertingResponse(const std::filesystem::path& file) {
    constexpr std::array samples{0.0F, 0.0F, -0.5F, 0.0F};
    WavBuilder{}.format({}).floatData(samples).writeTo(file);
}

} // namespace

TEST_CASE("The built-in cabinet sounds like an open-back combo", "[engine][units]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    CAPTURE(sampleRate);
    OpenBackCabinetUnit unit;
    unit.prepare(specFor(sampleRate));

    const auto response = clickThrough(unit, sampleRate);
    const auto level = [&](double frequency) {
        return responseDb(response, frequency, sampleRate);
    };

    CHECK(level(100.0) > level(200.0) + 2.0);  // Resonance
    CHECK(level(50.0) < level(100.0) - 10.0);  // Open back
    CHECK(level(430.0) < level(200.0) - 2.0);  // Low-mid dip
    CHECK(level(3000.0) > level(800.0) + 4.0); // Presence
    CHECK(level(8000.0) < level(3000.0) - 20.0);
    CHECK(level(12000.0) < level(3000.0) - 40.0);
}

TEST_CASE("The built-in cabinet sounds the same at every sample rate", "[engine][units]") {
    const double frequency = GENERATE(82.0, 100.0, 440.0, 1000.0, 3000.0, 6000.0);
    CAPTURE(frequency);
    OpenBackCabinetUnit low;
    OpenBackCabinetUnit high;
    low.prepare(specFor(44100.0));
    high.prepare(specFor(96000.0));

    const double lowLevel = responseDb(clickThrough(low, 44100.0), frequency, 44100.0);
    const double highLevel = responseDb(clickThrough(high, 96000.0), frequency, 96000.0);

    CHECK_THAT(lowLevel, WithinAbs(highLevel, 0.3));
}

TEST_CASE("The cabinet adds no delay", "[engine][units]") {
    const TemporaryFolder folder;
    writeInvertingResponse(folder.path() / "response.wav");
    OpenBackCabinetUnit unit;
    REQUIRE(unit.loadFile(folder.path() / "response.wav"));
    unit.prepare(specFor(sessionRate));

    const auto response = clickThrough(unit);

    CHECK(unit.latencySamples() == 0);
    CHECK(response.front() < -0.5F);
}

TEST_CASE("The cabinet's cuts leave the guitar range alone by default", "[engine][units]") {
    const double frequency = GENERATE(82.0, 440.0, 2000.0, 8000.0);
    CAPTURE(frequency);
    const TemporaryFolder folder;
    writeInvertingResponse(folder.path() / "response.wav");
    OpenBackCabinetUnit unit;
    REQUIRE(unit.loadFile(folder.path() / "response.wav"));
    unit.prepare(specFor(sessionRate));

    const auto response = clickThrough(unit);

    CHECK_THAT(responseDb(response, frequency, sessionRate), WithinAbs(0.0, 0.15));
}

TEST_CASE("The cabinet's controls change its sound", "[engine][units]") {
    OpenBackCabinetUnit normal;
    OpenBackCabinetUnit changed;
    normal.prepare(specFor(sessionRate));
    changed.prepare(specFor(sessionRate));
    changed.setParameter(OpenBackCabinetUnit::lowCut, 200.0F);
    changed.setParameter(OpenBackCabinetUnit::highCut, 3000.0F);
    changed.setParameter(OpenBackCabinetUnit::level, -6.0F);
    changed.reset();

    const auto before = clickThrough(normal);
    const auto after = clickThrough(changed);
    const auto change = [&](double frequency) {
        return responseDb(after, frequency, sessionRate) -
               responseDb(before, frequency, sessionRate);
    };

    CHECK_THAT(change(200.0), WithinAbs(-9.0, 0.3));
    CHECK_THAT(change(800.0), WithinAbs(-6.0, 0.3));
    CHECK_THAT(change(3000.0), WithinAbs(-9.0, 0.3));
}

TEST_CASE("The cabinet's cuts and level move without clicks", "[engine][units]") {
    const int parameter = GENERATE(
        int{OpenBackCabinetUnit::lowCut},
        int{OpenBackCabinetUnit::highCut},
        int{OpenBackCabinetUnit::level}
    );
    const auto& range =
        OpenBackCabinetUnit::staticDescription().parameters[static_cast<std::size_t>(parameter)];
    CAPTURE(range.id);
    OpenBackCabinetUnit unit;
    unit.prepare(specFor(sessionRate));
    TestAudio audio{1, specFor(sessionRate).maximumBlockSize};
    // 100 Hz fits the block exactly, so the tone continues over block borders.
    audio.fillWithSine(100.0F, 0.5F, sessionRate);
    unit.process(audio.block());
    float previous = audio.channel(0).back();
    float largestStep = 0.0F;

    for (const float value : {range.minimum, range.maximum, range.minimum}) {
        audio.fillWithSine(100.0F, 0.5F, sessionRate);
        unit.setParameter(parameter, value);
        unit.process(audio.block());
        for (const float sample : audio.channel(0)) {
            largestStep = std::max(largestStep, std::abs(sample - previous));
            previous = sample;
        }
    }

    // At the highest level the tone itself moves by up to 0.036 per sample.
    CHECK(largestStep < 0.04F);
}

TEST_CASE("A slot plays the user's impulse response", "[engine][units]") {
    const TemporaryFolder folder;
    writeInvertingResponse(folder.path() / "response.wav");
    UnitSlot slot{std::make_unique<OpenBackCabinetUnit>()};

    const bool wasLoaded = slot.loadFile(folder.path() / "response.wav");
    slot.prepare(specFor(sessionRate));
    const auto response = clickThrough(slot);

    CHECK(wasLoaded);
    CHECK_THAT(responseDb(response, 100.0, sessionRate), WithinAbs(0.0, 0.2));
    CHECK_THAT(responseDb(response, 8000.0, sessionRate), WithinAbs(0.0, 0.2));
}

TEST_CASE("An unusable file leaves the cabinet's sound as it was", "[engine][units]") {
    const TemporaryFolder folder;
    const auto good = folder.path() / "good.wav";
    const auto damaged = folder.path() / "damaged.wav";
    const auto silent = folder.path() / "silent.wav";
    writeInvertingResponse(good);
    WavBuilder{}.text("not a wav file").writeTo(damaged);
    WavBuilder{}.format({}).floatData(std::array{0.0F, 0.0F}).writeTo(silent);
    UnitSlot slot{std::make_unique<OpenBackCabinetUnit>()};
    REQUIRE(slot.loadFile(good));
    slot.prepare(specFor(sessionRate));
    const auto before = clickThrough(slot);

    CHECK_FALSE(slot.loadFile(damaged));
    CHECK_FALSE(slot.loadFile(silent));
    CHECK_FALSE(slot.loadFile(folder.path() / "missing.wav"));
    slot.prepare(specFor(sessionRate));

    CHECK(clickThrough(slot) == before);
}
