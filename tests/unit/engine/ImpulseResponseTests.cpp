#include "engine/cab/ImpulseResponse.h"
#include "tests/support/FrequencyResponse.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

using Catch::Matchers::WithinAbs;
using valtor::engine::makeImpulseResponse;
using valtor::engine::resample;
using valtor::tests::responseDb;

namespace {

constexpr double twoPi = 2.0 * std::numbers::pi;

std::vector<float> sine(double frequency, double sampleRate, std::size_t length) {
    std::vector<float> result(length);
    for (std::size_t i = 0; i < length; ++i) {
        result[i] =
            static_cast<float>(std::sin(twoPi * frequency * static_cast<double>(i) / sampleRate));
    }
    return result;
}

/// Decaying 400 Hz tone, starting at full level.
std::vector<float> decayingTone(double sampleRate, double seconds) {
    std::vector<float> result(static_cast<std::size_t>(seconds * sampleRate));
    for (std::size_t i = 0; i < result.size(); ++i) {
        const double time = static_cast<double>(i) / sampleRate;
        result[i] = static_cast<float>(std::exp(-time * 300.0) * std::cos(twoPi * 400.0 * time));
    }
    return result;
}

} // namespace

TEST_CASE("Resampling keeps a tone's pitch, level and timing", "[engine][cab]") {
    const double sourceRate = GENERATE(44100.0, 48000.0, 96000.0, 192000.0);
    const double targetRate = GENERATE(44100.0, 48000.0, 96000.0);
    const double frequency = GENERATE(100.0, 1000.0, 10000.0, 18000.0);
    CAPTURE(sourceRate, targetRate, frequency);
    const auto source = sine(frequency, sourceRate, static_cast<std::size_t>(sourceRate / 50.0));
    const auto expected = sine(frequency, targetRate, static_cast<std::size_t>(targetRate / 50.0));

    const auto result = resample(source, sourceRate, targetRate);

    REQUIRE(result.size() + 2 >= expected.size());
    float largestError = 0.0F;
    // The ends are left out, because the tone starts and stops abruptly there.
    for (std::size_t i = expected.size() / 4; i < expected.size() * 3 / 4; ++i) {
        largestError = std::max(largestError, std::abs(result[i] - expected[i]));
    }
    CHECK(largestError < 0.001F);
}

TEST_CASE("Resampling to a lower rate removes sound that no longer fits", "[engine][cab]") {
    const auto source = sine(30000.0, 96000.0, 9600);

    const auto result = resample(source, 96000.0, 44100.0);

    const auto middle = std::span{result}.subspan(result.size() / 4, result.size() / 2);
    CHECK(std::ranges::all_of(middle, [](float sample) { return std::abs(sample) < 0.001F; }));
}

TEST_CASE("An impulse response loses its leading silence", "[engine][cab]") {
    const double sourceRate = GENERATE(44100.0, 48000.0);
    std::vector<float> recording(5000, 0.0001F);
    const auto tone = decayingTone(sourceRate, 0.02);
    recording.insert(recording.end(), tone.begin(), tone.end());

    const auto response = makeImpulseResponse(recording, sourceRate, 48000.0);

    REQUIRE(response);
    const auto peak = std::ranges::max_element(*response, {}, [](float x) { return std::abs(x); });
    // Conversion to another rate may round the sharp start off a little.
    CHECK(peak - response->begin() <= 2);
}

TEST_CASE("An impulse response is short and fades out", "[engine][cab]") {
    const double sessionRate = GENERATE(44100.0, 48000.0, 96000.0);
    const std::vector<float> recording(48000, 1.0F);

    const auto response = makeImpulseResponse(recording, 48000.0, sessionRate);

    REQUIRE(response);
    CHECK(
        response->size() == static_cast<std::size_t>(std::lround(sessionRate * 2048.0 / 48000.0))
    );
    CHECK_THAT(response->back(), WithinAbs(0.0, 1e-6));
}

TEST_CASE("Impulse responses are equally loud whatever their level and rate", "[engine][cab]") {
    const double sourceRate = GENERATE(44100.0, 96000.0);
    const double sessionRate = GENERATE(44100.0, 48000.0, 96000.0);
    const float recordedLevel = GENERATE(0.001F, 1.0F, 1e30F);
    CAPTURE(sourceRate, sessionRate, recordedLevel);
    auto recording = decayingTone(sourceRate, 0.03);
    for (float& sample : recording) {
        sample *= recordedLevel;
    }

    const auto response = makeImpulseResponse(recording, sourceRate, sessionRate);

    REQUIRE(response);
    double power = 0.0;
    constexpr int numFrequencies = 40;
    for (int i = 0; i < numFrequencies; ++i) {
        const double frequency = 80.0 * std::exp2(static_cast<double>(i) * 0.15); // To 4.6 kHz
        power += std::pow(10.0, responseDb(*response, frequency, sessionRate) / 10.0);
    }
    CHECK_THAT(10.0 * std::log10(power / numFrequencies), WithinAbs(0.0, 0.5));
}

TEST_CASE("Recordings without sound for guitar are refused", "[engine][cab]") {
    CHECK_FALSE(makeImpulseResponse({}, 48000.0, 48000.0));
    CHECK_FALSE(makeImpulseResponse(std::vector<float>(1000, 0.0F), 48000.0, 48000.0));
    std::vector<float> highestTone(4000, 1.0F);
    for (std::size_t i = 1; i < highestTone.size(); i += 2) {
        highestTone[i] = -1.0F;
    }
    CHECK_FALSE(makeImpulseResponse(highestTone, 48000.0, 48000.0));
}
