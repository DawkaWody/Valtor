#include "engine/dsp/RateConverter.h"

#include "engine/dsp/DotProduct.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace valtor::engine {

namespace {

/// With this many, interpolating between them is more exact than the filter.
constexpr int numPhases = 512;

constexpr double highestFrequency = 20000.0;
/// 20 kHz at 44.1 kHz.
constexpr double highestShareOfRate = highestFrequency / 44100.0;

/// Kaiser window for 84 dB of rejection, and the width it needs.
constexpr double windowShape = 0.1102 * (84.0 - 8.7);
constexpr double widthFactor = (84.0 - 8.0) / (2.285 * 2.0 * std::numbers::pi);

/// The dot product is fastest with multiples of 16 samples.
constexpr int widthStep = 8;

/// The modified Bessel function of order zero, from its power series.
double besselI0(double x) {
    double sum = 1.0;
    double term = 1.0;
    for (int i = 1; term > sum * 1e-12; ++i) {
        const double factor = x / (2.0 * i);
        term *= factor * factor;
        sum += term;
    }
    return sum;
}

/// Low-pass filter with a Kaiser window. Time is in input samples.
double windowedSinc(double time, double cutoff, double halfWidth) {
    const double edge = time / halfWidth;
    if (std::abs(edge) >= 1.0) {
        return 0.0;
    }
    const double angle = 2.0 * std::numbers::pi * cutoff * time;
    const double sinc = std::abs(angle) < 1e-9 ? 1.0 : std::sin(angle) / angle;
    return sinc * besselI0(windowShape * std::sqrt(1.0 - edge * edge));
}

} // namespace

void RateConverter::prepare(int newInputRate, int newOutputRate, int maximumBacklog) {
    assert(newInputRate > 0 && newOutputRate > 0 && maximumBacklog >= 0);
    inputRate = newInputRate;
    outputRate = newOutputRate;

    // The filter falls from the highest wanted frequency to the lowest one that
    // aliases onto the wanted range. Half the lower rate is in the middle.
    const double lowerRate = std::min(inputRate, outputRate);
    const double passBand = std::min(highestFrequency, highestShareOfRate * lowerRate);
    const double transition = (lowerRate - 2.0 * passBand) / inputRate;
    const double cutoff = lowerRate / 2.0 / inputRate;
    const auto steps = static_cast<int>(std::ceil(widthFactor / transition / 2.0 / widthStep));
    halfWidth = steps * widthStep;

    const auto length = 2 * static_cast<std::size_t>(halfWidth);
    kernels.clear();
    kernels.reserve((numPhases + 1) * length);
    std::vector<double> weights(length);
    for (int phase = 0; phase <= numPhases; ++phase) {
        const double start = static_cast<double>(phase) / numPhases + halfWidth - 1;
        double sum = 0.0;
        for (std::size_t i = 0; i < length; ++i) {
            weights[i] = windowedSinc(start - static_cast<double>(i), cutoff, halfWidth);
            sum += weights[i];
        }
        for (const double weight : weights) {
            kernels.push_back(static_cast<float>(weight / sum));
        }
    }

    const auto needed = length + static_cast<std::size_t>(maximumBacklog) + 1;
    history.assign(2 * std::bit_ceil(needed), 0.0F);
    reset(0);
}

void RateConverter::reset(int delay) noexcept {
    std::ranges::fill(history, 0.0F);
    numPushed = 0;
    // Rounds down, so that the fraction is never negative.
    const std::int64_t start = -static_cast<std::int64_t>(delay) * inputRate;
    fraction = (start % outputRate + outputRate) % outputRate;
    position = (start - fraction) / outputRate;
}

void RateConverter::push(float sample) noexcept {
    const std::size_t size = history.size() / 2;
    const std::size_t index = static_cast<std::size_t>(numPushed) & (size - 1);
    history[index] = sample;
    history[index + size] = sample;
    ++numPushed;
}

bool RateConverter::hasOutput() const noexcept {
    return position + halfWidth < numPushed;
}

std::span<const float> RateConverter::kernel(int phase) const noexcept {
    const auto length = 2 * static_cast<std::size_t>(halfWidth);
    return std::span{kernels}.subspan(static_cast<std::size_t>(phase) * length, length);
}

float RateConverter::next() noexcept {
    assert(hasOutput());
    const std::size_t size = history.size() / 2;
    // Before the first sample, this wraps around to the silence at the end.
    const auto first = static_cast<std::size_t>(position - halfWidth + 1) & (size - 1);
    const auto samples = std::span{history}.subspan(first, 2 * static_cast<std::size_t>(halfWidth));

    const std::int64_t scaled = fraction * numPhases;
    const auto phase = static_cast<int>(scaled / outputRate);
    const float mix = static_cast<float>(scaled % outputRate) / static_cast<float>(outputRate);
    float result = dotProduct(kernel(phase), samples);
    if (mix > 0.0F) {
        result += mix * (dotProduct(kernel(phase + 1), samples) - result);
    }

    fraction += inputRate;
    position += fraction / outputRate;
    fraction %= outputRate;
    return result;
}

} // namespace valtor::engine
