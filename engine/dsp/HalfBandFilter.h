#pragma once

#include <array>
#include <cstddef>

namespace valtor::engine {

/// Doubles or halves the sample rate of one channel.
///
/// An elliptic half-band filter split into two chains of allpass sections, which
/// run at the lower rate. It delays the sound far less than a linear-phase filter
/// of the same strength. See R. A. Valenzuela and A. G. Constantinides, "Digital
/// signal processing schemes for efficient interpolation and decimation", IEE
/// Proceedings G, 1983.
template <std::size_t NumSections>
class HalfBandFilter {
public:
    using Coefficients = std::array<double, NumSections>;

    explicit HalfBandFilter(const Coefficients& allpassCoefficients) noexcept
        : coefficients(allpassCoefficients) {}

    void reset() noexcept { sections = {}; }

    /// Turns one sample into two at twice the rate.
    [[nodiscard]] std::array<double, 2> upsample(double input) noexcept {
        return {runChain(0, input), runChain(1, input)};
    }

    /// Turns two samples into one at half the rate.
    [[nodiscard]] double downsample(double first, double second) noexcept {
        return 0.5 * (runChain(0, second) + runChain(1, first));
    }

private:
    struct Section {
        double previousInput = 0.0;
        double previousOutput = 0.0;
    };

    /// Even sections belong to the first chain and odd ones to the second.
    [[nodiscard]] double runChain(std::size_t firstSection, double value) noexcept {
        for (std::size_t i = firstSection; i < NumSections; i += 2) {
            auto& section = sections[i];
            const double output =
                coefficients[i] * (value - section.previousOutput) + section.previousInput;
            section.previousInput = value;
            section.previousOutput = output;
            value = output;
        }
        return value;
    }

    Coefficients coefficients;
    std::array<Section, NumSections> sections{};
};

} // namespace valtor::engine
