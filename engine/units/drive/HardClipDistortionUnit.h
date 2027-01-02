#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/DiodeSwitch.h"
#include "engine/dsp/OnePoleHighPass.h"
#include "engine/dsp/OnePoleLowPass.h"
#include "engine/dsp/OpAmpGainStage.h"
#include "engine/dsp/Oversampler.h"
#include "engine/dsp/QualityCircuits.h"
#include "engine/dsp/SmoothedValue.h"

namespace valtor::engine {

/// Distortion that amplifies the guitar with a slow op-amp and then cuts off
/// everything above the voltage of two diodes.
class HardClipDistortionUnit final : public Unit {
public:
    enum Parameter : int { distortion, tone, level, diodes };

    HardClipDistortionUnit() noexcept;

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
        void
        setKnobs(double newFeedbackOhms, double newToneOhms, const DiodePair& newDiodes) noexcept;
        [[nodiscard]] double process(double input) noexcept;

        int factor;
        Oversampler oversampler;
        OpAmpGainStage gainStage;
        OnePoleHighPass couplingCapacitor;
        DiodePair diodes = diodePair(DiodeKind::silicon);
        double diodeVolts = 0.0;
        OnePoleLowPass toneFilter;
    };

    void applyKnobs(Circuit& circuit) const noexcept;

    QualityCircuits<Circuit> circuits;

    SmoothedValue feedbackOhms;
    SmoothedValue toneOhms;
    SmoothedValue levelGain;
    DiodeSwitch diodeSwitch;
};

} // namespace valtor::engine
