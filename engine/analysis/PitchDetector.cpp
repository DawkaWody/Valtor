#include "engine/analysis/PitchDetector.h"

#include "engine/dsp/DotProduct.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <numeric>
#include <vector>

namespace valtor::engine {

namespace {

constexpr double pi = std::numbers::pi;

constexpr double longestAnalysisSeconds = 0.2;
/// Part of the sound used to find the rough period. Enough for two periods of
/// the lowest note, and short enough to be cheap.
constexpr double searchSeconds = 0.1;

/// The analysis runs at this rate or up to twice as fast. It keeps the third
/// harmonic of the highest note, which tells its octave.
constexpr double lowestAnalysisRate = 22000.0;
constexpr double filterCutoff = 4500.0;
constexpr double filterSeconds = 0.0016;

/// Quieter sound is treated as silence: about -66 dB below full scale.
constexpr double silenceLevel = 0.0005;

/// The first peak this close to the best one is the period. Lower values risk
/// choosing half the period, higher ones twice the period.
constexpr double peakTolerance = 0.97;
/// How much clarity may drop when comparing sound further apart.
constexpr double refinementTolerance = 0.95;

/// Where a peak lies between samples, and its height.
struct Peak {
    double lag;
    double height;
};

/// Compares sound with a delayed copy of itself.
class SelfSimilarity {
public:
    explicit SelfSimilarity(std::span<const float> soundToCompare)
        : sound(soundToCompare)
        , energyBefore{0.0} {
        energyBefore.reserve(sound.size() + 1);
        for (const float sample : sound) {
            const auto value = static_cast<double>(sample);
            energyBefore.push_back(energyBefore.back() + value * value);
        }
    }

    [[nodiscard]] double totalEnergy() const { return energyBefore.back(); }

    /// The "normalised square difference" of McLeod and Wyvill: 1 if the sound
    /// repeats exactly after this many samples, about 0 if it is unrelated.
    [[nodiscard]] double at(std::size_t lag) const {
        assert(lag <= sound.size());
        const auto length = sound.size() - lag;
        const double energy = energyBefore[length] + totalEnergy() - energyBefore[lag];
        const float product = dotProduct(sound.first(length), sound.last(length));
        return energy > 0.0 ? 2.0 * static_cast<double>(product) / energy : 0.0;
    }

private:
    std::span<const float> sound;
    /// The energy of all samples before each position.
    std::vector<double> energyBefore;
};

/// Fits a parabola through three neighbouring values. The highest must be in the middle,
/// which keeps the peak within half a sample of it.
Peak interpolatePeak(std::size_t lag, double before, double middle, double after) {
    const double curvature = before - 2.0 * middle + after;
    if (curvature >= 0.0) {
        return {.lag = static_cast<double>(lag), .height = middle};
    }
    const double offset = 0.5 * (before - after) / curvature;
    return {
        .lag = static_cast<double>(lag) + offset,
        .height = middle - 0.25 * (before - after) * offset,
    };
}

/// Finds the highest point of every positive section after the first.
std::vector<Peak> findPeaks(const std::vector<double>& similarities) {
    std::vector<Peak> peaks;
    std::size_t lag = 0;
    const auto lastLag = similarities.size() - 1;
    while (lag < lastLag && similarities[lag] > 0.0) {
        ++lag; // Every sound resembles itself a moment later.
    }
    while (lag < lastLag) {
        std::size_t best = 0;
        while (lag < lastLag && similarities[lag] <= 0.0) {
            ++lag;
        }
        for (; lag < lastLag && similarities[lag] > 0.0; ++lag) {
            const bool isPeak = similarities[lag] > similarities[lag - 1] &&
                                similarities[lag] >= similarities[lag + 1];
            if (isPeak && (best == 0 || similarities[lag] > similarities[best])) {
                best = lag;
            }
        }
        if (best > 0) {
            peaks.push_back(interpolatePeak(
                best, similarities[best - 1], similarities[best], similarities[best + 1]
            ));
        }
    }
    return peaks;
}

/// Measures the period over 2, 4, 8... repetitions. An error in finding the
/// peak is divided by the number of repetitions.
double refinePeriod(std::span<const float> sound, Peak rough) {
    const SelfSimilarity similarity{sound};
    double period = rough.lag;
    for (int repetitions = 2; period * repetitions < static_cast<double>(sound.size()) / 2.0;
         repetitions *= 2) {
        const auto centre = static_cast<std::size_t>(std::lround(period * repetitions));
        std::size_t best = centre - 2;
        double bestSimilarity = similarity.at(best);
        for (std::size_t lag = centre - 1; lag <= centre + 2; ++lag) {
            if (const double candidate = similarity.at(lag); candidate > bestSimilarity) {
                best = lag;
                bestSimilarity = candidate;
            }
        }
        const double before = similarity.at(best - 1);
        const double after = similarity.at(best + 1);
        if (before > bestSimilarity || after > bestSimilarity) {
            break; // No peak here, as when the note changes. A parabola could end anywhere.
        }
        const auto peak = interpolatePeak(best, before, bestSimilarity, after);
        if (peak.height < refinementTolerance * rough.height) {
            break;
        }
        period = peak.lag / repetitions;
    }
    return period;
}

/// A low-pass filter for reducing the sample rate: a sinc with a Hann window.
std::vector<float> makeLowPassFilter(double sampleRate) {
    const double halfLength = std::floor(filterSeconds * sampleRate / 2.0);
    const double cutoff = std::min(filterCutoff / sampleRate, 0.4);
    std::vector<float> filter(static_cast<std::size_t>(2.0 * halfLength) + 1);
    for (std::size_t i = 0; i < filter.size(); ++i) {
        const double distance = static_cast<double>(i) - halfLength;
        const double sinc = distance == 0.0
                                ? 2.0 * cutoff
                                : std::sin(2.0 * pi * cutoff * distance) / (pi * distance);
        const double window = 0.5 + 0.5 * std::cos(pi * distance / (halfLength + 1.0));
        filter[i] = static_cast<float>(sinc * window);
    }
    return filter;
}

/// Keeps every factor-th sample after removing high sound, which would
/// otherwise turn into false low sound. Also removes any constant offset.
std::vector<float>
reduceSampleRate(std::span<const float> samples, std::size_t factor, double sampleRate) {
    const auto filter = makeLowPassFilter(sampleRate);
    std::vector<float> reduced;
    for (std::size_t start = 0; start + filter.size() <= samples.size(); start += factor) {
        reduced.push_back(dotProduct(filter, samples.subspan(start, filter.size())));
    }
    if (!reduced.empty()) {
        const double total = std::accumulate(reduced.begin(), reduced.end(), 0.0);
        const auto average = static_cast<float>(total / static_cast<double>(reduced.size()));
        for (float& sample : reduced) {
            sample -= average;
        }
    }
    return reduced;
}

/// Finds the shortest repeating period in the sound, to within a sample.
std::optional<Peak> findPeriod(std::span<const float> sound, double sampleRate) {
    const auto longestLag = std::min(
        sound.size() / 2, static_cast<std::size_t>(sampleRate / lowestDetectedFrequency) + 2
    );
    const SelfSimilarity similarity{sound};
    // Written so that sound with invalid numbers counts as silence too.
    const bool isAudible =
        longestLag > 2 &&
        similarity.totalEnergy() > silenceLevel * silenceLevel * static_cast<double>(sound.size());
    if (!isAudible) {
        return std::nullopt;
    }

    std::vector<double> similarities;
    for (std::size_t lag = 0; lag <= longestLag; ++lag) {
        similarities.push_back(similarity.at(lag));
    }
    const auto peaks = findPeaks(similarities);
    if (peaks.empty()) {
        return std::nullopt;
    }
    const double highest = std::ranges::max(peaks, {}, &Peak::height).height;
    return *std::ranges::find_if(peaks, [highest](const Peak& peak) {
        return peak.height >= peakTolerance * highest;
    });
}

} // namespace

std::optional<DetectedPitch> detectPitch(std::span<const float> samples, double sampleRate) {
    const auto longest = static_cast<std::size_t>(longestAnalysisSeconds * sampleRate);
    const double factor = std::max(1.0, std::floor(sampleRate / lowestAnalysisRate));
    const double rate = sampleRate / factor;
    const auto reduced = reduceSampleRate(
        samples.last(std::min(samples.size(), longest)),
        static_cast<std::size_t>(factor),
        sampleRate
    );
    const std::span<const float> sound{reduced};
    const auto searched =
        sound.last(std::min(sound.size(), static_cast<std::size_t>(searchSeconds * rate)));

    const auto period = findPeriod(searched, rate);
    if (!period || period->height < static_cast<double>(minimumPitchClarity)) {
        return std::nullopt;
    }
    const double frequency = rate / refinePeriod(sound, *period);
    if (frequency < lowestDetectedFrequency || frequency > highestDetectedFrequency) {
        return std::nullopt;
    }
    return DetectedPitch{
        .frequency = frequency,
        .clarity = static_cast<float>(std::min(period->height, 1.0)),
    };
}

} // namespace valtor::engine
