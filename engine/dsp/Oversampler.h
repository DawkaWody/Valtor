#pragma once

#include "engine/dsp/HalfBandFilter.h"

#include <array>

namespace valtor::engine {

/// Runs a distorting process at four times the sample rate, so that the
/// harmonics it creates don't fold back as aliasing. For one channel.
///
/// Going up and down again delays low and middle frequencies by about 4.4
/// samples (0.09 ms at 48 kHz), too little to need latency compensation.
class Oversampler {
public:
    static constexpr int factor = 4;
    using Samples = std::array<double, factor>;

    Oversampler() noexcept;

    void reset() noexcept;

    /// Turns one sample into four at the higher rate.
    [[nodiscard]] Samples upsample(double input) noexcept {
        const auto [first, second] = outerUp.upsample(input);
        const auto [a, b] = innerUp.upsample(first);
        const auto [c, d] = innerUp.upsample(second);
        return {a, b, c, d};
    }

    /// Turns four samples at the higher rate back into one.
    [[nodiscard]] double downsample(const Samples& samples) noexcept {
        const double first = innerDown.downsample(samples[0], samples[1]);
        const double second = innerDown.downsample(samples[2], samples[3]);
        return outerDown.downsample(first, second);
    }

private:
    /// Between the original and the double rate, where the filter must be steep.
    using OuterFilter = HalfBandFilter<8>;
    /// Between the double and the fourfold rate, where a gentle filter is enough.
    using InnerFilter = HalfBandFilter<4>;

    OuterFilter outerUp;
    OuterFilter outerDown;
    InnerFilter innerUp;
    InnerFilter innerDown;
};

} // namespace valtor::engine
