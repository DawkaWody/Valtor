#include "engine/cab/ImpulseResponse.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <numeric>
#include <utility>

namespace valtor::engine {

namespace {

constexpr double pi = std::numbers::pi;

/// Zero crossings of the sinc on each side. More gives a steeper filter.
constexpr double sincHalfWidth = 48.0;
/// Leaves room for the filter's slope below half the lower sample rate.
constexpr double resamplingBandwidth = 0.94;

/// Sound more than 40 dB below the peak counts as silence before the start.
constexpr float onsetThreshold = 0.01F;
constexpr double fadeOutSeconds = 0.005;

constexpr double lowestLoudnessFrequency = 80.0;
constexpr double highestLoudnessFrequency = 5000.0;
constexpr int loudnessStepsPerOctave = 6;
/// A response with less than this share of its sound in the guitar range would
/// need an absurd boost.
constexpr double minimumUsefulShare = 1e-3;

/// Blackman window, for positions from -1 to 1.
double window(double position) {
    return 0.42 + 0.5 * std::cos(pi * position) + 0.08 * std::cos(2.0 * pi * position);
}

double sinc(double x) {
    return std::abs(x) < 1e-9 ? 1.0 : std::sin(pi * x) / (pi * x);
}

std::span<const float> withoutLeadingSilence(std::span<const float> samples) {
    float peak = 0.0F;
    for (const float sample : samples) {
        peak = std::max(peak, std::abs(sample));
    }
    const auto start = std::ranges::find_if(samples, [peak](float sample) {
        return std::abs(sample) > onsetThreshold * peak;
    });
    return {start, samples.end()};
}

double loudness(std::span<const float> response, double sampleRate) {
    const auto powers = loudnessSpectrum(response, sampleRate);
    const double sum = std::accumulate(powers.begin(), powers.end(), 0.0);
    return std::sqrt(sum / static_cast<double>(powers.size()));
}

void fadeOut(std::span<float> response, double sampleRate) {
    const auto wanted = static_cast<std::size_t>(fadeOutSeconds * sampleRate);
    const auto length = std::min(wanted, response.size() / 2);
    const auto tail = response.last(length);
    for (std::size_t i = 0; i < length; ++i) {
        const double position = static_cast<double>(i + 1) / static_cast<double>(length);
        tail[i] *= static_cast<float>(0.5 + 0.5 * std::cos(pi * position));
    }
}

} // namespace

std::vector<double> loudnessFrequencies() {
    const double octaves = std::log2(highestLoudnessFrequency / lowestLoudnessFrequency);
    std::vector<double> frequencies(static_cast<std::size_t>(octaves * loudnessStepsPerOctave) + 1);
    for (std::size_t step = 0; step < frequencies.size(); ++step) {
        frequencies[step] =
            lowestLoudnessFrequency * std::exp2(static_cast<double>(step) / loudnessStepsPerOctave);
    }
    return frequencies;
}

std::vector<double> loudnessSpectrum(std::span<const float> response, double sampleRate) {
    auto powers = loudnessFrequencies();
    for (double& value : powers) {
        const double frequency = std::exchange(value, 0.0);
        const auto rotation = std::polar(1.0, -2.0 * pi * frequency / sampleRate);
        std::complex<double> phase{1.0};
        std::complex<double> sum;
        for (const float sample : response) {
            sum += static_cast<double>(sample) * phase;
            phase *= rotation;
        }
        value = std::norm(sum);
    }
    return powers;
}

std::vector<float> resample(std::span<const float> samples, double sourceRate, double targetRate) {
    if (sourceRate == targetRate || samples.empty()) {
        return {samples.begin(), samples.end()};
    }
    const double step = sourceRate / targetRate;
    const double bandwidth = resamplingBandwidth * std::min(1.0, targetRate / sourceRate);
    const double halfWidth = sincHalfWidth / bandwidth;
    const auto lastInput = static_cast<double>(samples.size() - 1);

    std::vector<float> result(static_cast<std::size_t>(lastInput / step) + 1);
    for (std::size_t i = 0; i < result.size(); ++i) {
        const double centre = static_cast<double>(i) * step;
        const auto first = static_cast<std::size_t>(std::max(0.0, std::ceil(centre - halfWidth)));
        const auto last =
            static_cast<std::size_t>(std::min(lastInput, std::floor(centre + halfWidth)));
        double sum = 0.0;
        for (std::size_t input = first; input <= last; ++input) {
            const double distance = static_cast<double>(input) - centre;
            sum += samples[input] * sinc(distance * bandwidth) * window(distance / halfWidth);
        }
        result[i] = static_cast<float>(sum * bandwidth);
    }
    return result;
}

std::optional<std::vector<float>>
makeImpulseResponse(std::span<const float> recording, double sourceRate, double sessionRate) {
    // Everything after the longest useful length is dropped early, because
    // converting a long recording is slow.
    constexpr double secondsToConvert = 1.25 * maximumResponseSeconds;
    auto useful = withoutLeadingSilence(recording);
    useful = useful.first(
        std::min(useful.size(), static_cast<std::size_t>(secondsToConvert * sourceRate))
    );

    auto response = resample(useful, sourceRate, sessionRate);
    const auto longest =
        static_cast<std::size_t>(std::lround(maximumResponseSeconds * sessionRate));
    response.resize(std::min(response.size(), longest));
    fadeOut(response, sessionRate);

    double absoluteSum = 0.0;
    for (const float sample : response) {
        absoluteSum += std::abs(static_cast<double>(sample));
    }
    const double currentLoudness = loudness(response, sessionRate);
    // Written so that silence, an empty response and invalid numbers fail too.
    const bool isUsable =
        std::isfinite(absoluteSum) && currentLoudness > minimumUsefulShare * absoluteSum;
    if (!isUsable) {
        return std::nullopt;
    }
    for (float& sample : response) {
        sample = static_cast<float>(sample / currentLoudness);
    }
    return response;
}

} // namespace valtor::engine
