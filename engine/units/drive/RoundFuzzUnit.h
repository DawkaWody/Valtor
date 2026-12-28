#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/OnePoleHighPass.h"
#include "engine/dsp/OnePoleLowPass.h"
#include "engine/dsp/Oversampler.h"
#include "engine/dsp/QualityCircuits.h"
#include "engine/dsp/SmoothedValue.h"
#include "engine/dsp/TransistorPairFuzz.h"

namespace valtor::engine {

/// Fuzz with two germanium transistors, which reacts strongly to how loud the
/// guitar plays.
class RoundFuzzUnit final : public Unit {
public:
    enum Parameter : int { fuzz, tone, level };

    RoundFuzzUnit() noexcept;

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
        void setKnobs(double newFuzzPosition, double newToneOhms) noexcept;
        [[nodiscard]] double process(double input) noexcept;

        int factor;
        Oversampler oversampler;
        TransistorPairFuzz transistors;
        OnePoleHighPass outputCapacitor;
        OnePoleLowPass toneFilter;
    };

    void applyKnobs(Circuit& circuit) const noexcept;

    QualityCircuits<Circuit> circuits;

    SmoothedValue fuzzPosition;
    SmoothedValue toneOhms;
    SmoothedValue levelGain;
};

} // namespace valtor::engine
