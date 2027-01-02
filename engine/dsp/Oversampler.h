#pragma once

#include "engine/dsp/HalfBandFilter.h"

#include <array>
#include <cstddef>
#include <span>

namespace valtor::engine {

/// Runs a distorting process at 2, 4, 8 or 16 times the sample rate, so that the
/// harmonics it creates don't fold back as aliasing. For one channel.
///
/// Going up and down again delays low and middle frequencies by 3.7 samples at
/// the factors 2 and 4, by 4.1 at 8 and by 4.4 at 16 (at most 0.09 ms at 48 kHz). That is too
/// little to need latency compensation, and so similar that the factor can change
/// without moving the sound against a parallel path.
class Oversampler {
public:
    static constexpr std::size_t maximumFactor = 16;

    /// The factor must be 2, 4, 8 or 16.
    explicit Oversampler(int factor) noexcept;

    void reset() noexcept;

    /// Turns one sample into several, lets the process change each of them in
    /// order, and turns them back into one.
    template <typename Process>
    [[nodiscard]] double process(double input, Process&& changeSample) noexcept {
        return processTogether(input, [&changeSample](std::span<double> samples) {
            for (double& sample : samples) {
                sample = changeSample(sample);
            }
        });
    }

    /// The same for a process that takes all of these samples at once.
    template <typename Process>
    [[nodiscard]] double processTogether(double input, Process&& changeSamples) noexcept {
        Samples samples{};
        upsample(input, samples);
        changeSamples(std::span{samples}.first(std::size_t{2} << numInnerStages));
        return downsample(samples);
    }

private:
    using Samples = std::array<double, maximumFactor>;

    /// Between the original and the double rate, where the filter must be steep.
    using OuterFilter = HalfBandFilter<8>;
    /// Between two higher rates, where a gentle filter is enough.
    using InnerFilter = HalfBandFilter<4>;

    struct InnerStage {
        InnerStage() noexcept;

        InnerFilter up;
        InnerFilter down;
    };

    void upsample(double input, Samples& samples) noexcept {
        const auto [first, second] = outerUp.upsample(input);
        samples[0] = first;
        samples[1] = second;
        for (std::size_t stage = 0; stage < numInnerStages; ++stage) {
            const Samples slower = samples;
            for (std::size_t i = 0; i < std::size_t{2} << stage; ++i) {
                const auto [a, b] = innerStages[stage].up.upsample(slower[i]);
                samples[2 * i] = a;
                samples[2 * i + 1] = b;
            }
        }
    }

    [[nodiscard]] double downsample(Samples& samples) noexcept {
        for (std::size_t stage = numInnerStages; stage-- > 0;) {
            for (std::size_t i = 0; i < std::size_t{2} << stage; ++i) {
                samples[i] = innerStages[stage].down.downsample(samples[2 * i], samples[2 * i + 1]);
            }
        }
        const double output = outerDown.downsample(samples[0], samples[1]);
        if (numInnerStages > 0) {
            return output;
        }
        // An inner stage takes almost exactly one sample, which is missing here.
        const double previous = heldBack;
        heldBack = output;
        return previous;
    }

    std::size_t numInnerStages;
    OuterFilter outerUp;
    OuterFilter outerDown;
    std::array<InnerStage, 3> innerStages;
    double heldBack = 0.0;
};

} // namespace valtor::engine
