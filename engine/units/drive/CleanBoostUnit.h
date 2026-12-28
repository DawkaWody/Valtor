#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "engine/dsp/OnePoleHighPass.h"
#include "engine/dsp/Oversampler.h"
#include "engine/dsp/QualityCircuits.h"
#include "engine/dsp/SmoothedValue.h"

namespace valtor::engine {

/// Makes the guitar louder and hits the amp harder. It stays clean until the output
/// reaches the limits of its battery.
class CleanBoostUnit final : public Unit {
public:
    enum Parameter : int { boost, bass, treble };

    CleanBoostUnit() noexcept;

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void setQuality(Quality quality) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    /// The circuit for one channel in one quality.
    struct Circuit {
        explicit Circuit(Quality quality) noexcept;

        void prepare(double sampleRate) noexcept;
        void reset() noexcept;
        void setTone(const BiquadCoefficients& bass, const BiquadCoefficients& treble) noexcept;
        [[nodiscard]] double process(double input) noexcept;

        Oversampler oversampler;
        OnePoleHighPass inputCapacitor;
        Biquad bassFilter;
        Biquad trebleFilter;
        double gain = 1.0;
    };

    void applyKnobs(Circuit& circuit) const noexcept;
    void updateTone() noexcept;

    QualityCircuits<Circuit> circuits;
    double toneSampleRate = 48000.0;
    BiquadCoefficients bassCoefficients;
    BiquadCoefficients trebleCoefficients;

    SmoothedValue boostGain;
    SmoothedValue bassDb;
    SmoothedValue trebleDb;
};

} // namespace valtor::engine
