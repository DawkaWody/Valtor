#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
#include <vector>

namespace valtor::engine {

/// Two shelves and two freely tunable bands.
class ParametricEqUnit final : public Unit {
public:
    enum Parameter : int {
        lowFrequency,
        lowGain,
        lowMidFrequency,
        lowMidGain,
        lowMidQ,
        highMidFrequency,
        highMidGain,
        highMidQ,
        highFrequency,
        highGain,
    };

    ParametricEqUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    static constexpr std::size_t numBands = 4;
    using ChannelFilters = std::array<Biquad, numBands>;
    using BandCoefficients = std::array<BiquadCoefficients, numBands>;

    /// The current value of a parameter on its way to the latest setting.
    [[nodiscard]] double smoothed(Parameter parameter) const noexcept;
    [[nodiscard]] BandCoefficients calculateCoefficients() const noexcept;
    void moveSettings() noexcept;
    void useCoefficients(const BandCoefficients& coefficients) noexcept;
    void processMovingSection(AudioBlock block, int start, int length) noexcept;
    void processSection(AudioBlock block, int start, int length) noexcept;

    double sampleRate = 48000.0;
    /// One per parameter, advanced once per update. Logarithmic parameters are
    /// smoothed as logarithms.
    std::vector<SmoothedValue> settings;
    int samplesUntilUpdate = 0;

    // While knobs move, the filters go from the current to the next
    // coefficients in a straight line, because even small steps are audible.
    bool isMoving = false;
    BandCoefficients current;
    BandCoefficients next;

    std::vector<ChannelFilters> filters;
};

} // namespace valtor::engine
