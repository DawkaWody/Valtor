#include "engine/dsp/Convolver.h"
#include "tests/support/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <random>

using valtor::engine::Convolver;
using valtor::tests::AllocationGuard;

namespace {

std::vector<float> noise(std::size_t length, unsigned seed) {
    std::mt19937 random{seed};
    std::uniform_real_distribution<float> distribution{-1.0F, 1.0F};
    std::vector<float> result(length);
    std::ranges::generate(result, [&] { return distribution(random); });
    return result;
}

/// The textbook formula, slow but obviously right.
std::vector<float> convolve(const std::vector<float>& input, const std::vector<float>& response) {
    std::vector<float> result(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        double sum = 0.0;
        for (std::size_t j = 0; j <= std::min(i, response.size() - 1); ++j) {
            sum += static_cast<double>(response[j]) * static_cast<double>(input[i - j]);
        }
        result[i] = static_cast<float>(sum);
    }
    return result;
}

} // namespace

TEST_CASE("Convolver matches the textbook formula without delay", "[engine][dsp]") {
    const std::size_t responseLength = GENERATE(1U, 15U, 16U, 17U, 300U);
    const std::size_t blockSize = GENERATE(1U, 13U, 64U, 1000U);
    CAPTURE(responseLength, blockSize);
    const auto response = noise(responseLength, 1);
    auto audio = noise(2000, 2);
    const auto expected = convolve(audio, response);
    Convolver convolver;
    convolver.prepare(response);

    for (std::size_t start = 0; start < audio.size(); start += blockSize) {
        const auto size = std::min(blockSize, audio.size() - start);
        convolver.process(std::span{audio}.subspan(start, size));
    }

    float largestError = 0.0F;
    for (std::size_t i = 0; i < audio.size(); ++i) {
        largestError = std::max(largestError, std::abs(audio[i] - expected[i]));
    }
    CHECK(largestError < 1e-4F);
}

TEST_CASE("Convolver forgets earlier sound when reset", "[engine][dsp]") {
    Convolver convolver;
    convolver.prepare(noise(100, 1));
    auto audio = noise(500, 2);
    convolver.process(audio);
    std::vector<float> silence(200, 0.0F);

    convolver.reset();
    convolver.process(silence);

    CHECK(std::ranges::all_of(silence, [](float sample) { return sample == 0.0F; }));
}

TEST_CASE("Convolver does not allocate while playing", "[engine][dsp]") {
    Convolver convolver;
    convolver.prepare(noise(100, 1));
    auto audio = noise(1000, 2);

    const AllocationGuard guard;
    convolver.process(audio);

    CHECK(guard.allocationCount() == 0);
}

TEST_CASE("Convolver remembers sound that it skipped", "[engine][dsp]") {
    const auto response = noise(100, 1);
    auto audio = noise(1000, 2);
    auto expected = audio;
    Convolver complete;
    Convolver skipping;
    complete.prepare(response);
    skipping.prepare(response);

    complete.process(expected);
    skipping.skip(std::span{audio}.first(730));
    skipping.process(std::span{audio}.subspan(730));

    CHECK(std::ranges::equal(std::span{audio}.subspan(730), std::span{expected}.subspan(730)));
}
