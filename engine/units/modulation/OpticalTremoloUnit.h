#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/LowFrequencyOscillator.h"
#include "engine/dsp/SmoothedValue.h"

namespace valtor::engine {

/// The pulsing volume of an old amp, made with a lamp and a light-sensitive
/// resistor. All channels pulse together.
class OpticalTremoloUnit final : public Unit {
public:
    enum Parameter : int { speed, intensity };

    OpticalTremoloUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    [[nodiscard]] float nextGain() noexcept;

    LowFrequencyOscillator oscillator;
    SmoothedValue lowestGain{1.0F};
    double brighteningShare = 1.0;
    double darkeningShare = 1.0;
    /// How well the light-sensitive resistor conducts, from 0 to 1.
    double conductance = 0.0;
};

} // namespace valtor::engine
