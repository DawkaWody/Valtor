#pragma once

#include "engine/amp/PowerAmp.h"
#include "engine/amp/ToneStack.h"
#include "engine/amp/TriodeCurve.h"
#include "engine/amp/TriodeStage.h"
#include "engine/core/Unit.h"
#include "engine/dsp/Oversampler.h"
#include "engine/dsp/SmoothedValue.h"

#include <vector>

namespace valtor::engine {

/// A clean American combo amp without its speaker: input tube, tone stack,
/// volume, second tube, master and push-pull power amp.
class SparklingCleanAmpUnit final : public Unit {
public:
    enum Parameter : int { volume, bass, mid, treble, presence, master };

    SparklingCleanAmpUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    /// The circuit for one channel.
    struct Channel {
        Channel(const TriodeCurve& triodeCurve, const PushPullCurve& pushPullCurve) noexcept;

        Oversampler oversampler;
        TriodeStage inputStage;
        ToneStack toneStack;
        TriodeStage secondStage;
        PowerAmp powerAmp;
    };

    /// Knob positions that need new filter coefficients. They advance once per
    /// controlInterval, because that calculation is too heavy for every sample.
    [[nodiscard]] bool areToneKnobsMoving() const noexcept;
    void advanceToneKnobs() noexcept;
    void applyToneKnobs() noexcept;

    std::vector<Channel> channels;

    SmoothedValue volumeGain;
    SmoothedValue masterGain;
    SmoothedValue bassPosition;
    SmoothedValue midPosition;
    SmoothedValue treblePosition;
    SmoothedValue presencePosition;
    int samplesUntilControl = 0;
};

} // namespace valtor::engine
