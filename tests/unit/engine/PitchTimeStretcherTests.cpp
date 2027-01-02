#include "engine/dsp/PitchTimeStretcher.h"
#include "tests/support/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

using Catch::Matchers::WithinAbs;
using valtor::engine::PitchTimeStretcher;

namespace {

constexpr int sampleRate = 48000;
constexpr int blockLength = 32;
constexpr double toneFrequency = 500.0;
constexpr double burstSeconds = 1.0;

/// A short, soft tone around one second, and silence otherwise.
std::vector<float> burst() {
    std::vector<float> samples(3 * static_cast<std::size_t>(sampleRate));
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double seconds = static_cast<double>(i) / sampleRate - burstSeconds;
        const double envelope = std::exp(-0.5 * std::pow(seconds / 0.02, 2.0));
        const double angle = 2.0 * std::numbers::pi * toneFrequency * seconds;
        samples[i] = static_cast<float>(0.5 * envelope * std::sin(angle));
    }
    return samples;
}

struct Result {
    std::vector<float> output;
    int allocations = 0;
};

/// The input from its beginning, without the delay.
Result stretch(const std::vector<float>& input, int speedPercent, float semitones) {
    PitchTimeStretcher stretcher;
    stretcher.prepare(sampleRate);
    Result result;
    const std::size_t numOutputs = input.size() / 2 * 100 / static_cast<std::size_t>(speedPercent);
    const auto delay = static_cast<std::size_t>(stretcher.outputLatency());
    result.output.assign(numOutputs + delay + blockLength, 0.0F);
    std::vector<float> right(blockLength);
    // The input must start in the past for the first samples to be complete.
    std::vector<float> start(static_cast<std::size_t>(stretcher.startLength()));
    const auto ahead = static_cast<std::size_t>(stretcher.inputLatency());
    std::copy_n(input.begin(), ahead, start.end() - static_cast<std::ptrdiff_t>(ahead));

    const valtor::tests::AllocationGuard guard;
    stretcher.setPitch(semitones);
    stretcher.reset();
    stretcher.start({start.data(), start.data()}, speedPercent / 100.0);
    const float* next = input.data() + ahead;
    int remainder = 0;
    for (std::size_t done = 0; done < numOutputs + delay; done += blockLength) {
        const int due = remainder + blockLength * speedPercent;
        remainder = due % 100;
        const PitchTimeStretcher::Output output{result.output.data() + done, right.data()};
        stretcher.process({next, next}, due / 100, output, blockLength);
        next += due / 100;
    }
    result.allocations = guard.allocationCount();
    result.output.erase(
        result.output.begin(), result.output.begin() + static_cast<std::ptrdiff_t>(delay)
    );
    return result;
}

/// The middle of the energy.
double centreSeconds(const std::vector<float>& samples) {
    double sum = 0.0;
    double weighted = 0.0;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double energy = static_cast<double>(samples[i]) * samples[i];
        sum += energy;
        weighted += energy * static_cast<double>(i) / sampleRate;
    }
    return weighted / sum;
}

/// Counted where the burst is loud.
double frequencyAround(const std::vector<float>& samples, double seconds) {
    const auto first = static_cast<std::size_t>((seconds - 0.02) * sampleRate);
    const auto last = static_cast<std::size_t>((seconds + 0.02) * sampleRate);
    std::vector<double> crossings;
    for (std::size_t i = first; i < last; ++i) {
        if (samples[i] < 0.0F && samples[i + 1] >= 0.0F) {
            const double step = static_cast<double>(samples[i + 1]) - samples[i];
            crossings.push_back(static_cast<double>(i) - samples[i] / step);
        }
    }
    REQUIRE(crossings.size() > 5);
    const double periods = static_cast<double>(crossings.size()) - 1.0;
    return periods * sampleRate / (crossings.back() - crossings.front());
}

} // namespace

TEST_CASE("PitchTimeStretcher changes speed and pitch on their own and in time", "[engine][dsp]") {
    const int speedPercent = GENERATE(50, 75, 100, 150);
    const int semitones = GENERATE(-12, -5, 0, 1, 12);
    CAPTURE(speedPercent, semitones);

    const auto result = stretch(burst(), speedPercent, static_cast<float>(semitones));

    const double expectedSeconds = burstSeconds * 100.0 / speedPercent;
    const double expectedFrequency = toneFrequency * std::exp2(semitones / 12.0);
    CHECK_THAT(centreSeconds(result.output), WithinAbs(expectedSeconds, 0.002));
    CHECK_THAT(
        frequencyAround(result.output, expectedSeconds),
        WithinAbs(expectedFrequency, 0.01 * expectedFrequency)
    );
    CHECK(result.allocations == 0);
}
