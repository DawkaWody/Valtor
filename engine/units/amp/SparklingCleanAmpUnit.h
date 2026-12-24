#pragma once

#include "engine/amp/PowerAmp.h"
#include "engine/amp/ToneStack.h"
#include "engine/amp/TriodeCurve.h"
#include "engine/amp/TriodeStage.h"
#include "engine/core/Unit.h"
#include "engine/dsp/Oversampler.h"
#include "engine/dsp/QualityFade.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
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
    void setQuality(Quality quality) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    /// Volume and master, which come between the parts of the circuit.
    struct Gains {
        double toSecondStage;
        double toPowerAmp;
    };

    /// The circuit for one channel in one quality.
    struct Circuit {
        Circuit(
            Quality quality, const TriodeCurve& triodeCurve, const PushPullCurve& pushPullCurve
        ) noexcept;

        void prepare(double sampleRate) noexcept;
        void reset() noexcept;
        [[nodiscard]] double process(double input, const Gains& gains) noexcept;

        int factor;
        Oversampler oversampler;
        TriodeStage inputStage;
        ToneStack toneStack;
        TriodeStage secondStage;
        PowerAmp powerAmp;
    };

    /// All circuits are ready, so that the quality can change while playing.
    struct Channel {
        Channel(const TriodeCurve& triodeCurve, const PushPullCurve& pushPullCurve) noexcept;

        [[nodiscard]] Circuit& circuit(Quality quality) noexcept {
            return circuits[static_cast<std::size_t>(quality)];
        }

        std::array<Circuit, numQualities> circuits;
    };

    /// Knob positions that need new filter coefficients. They advance once per
    /// controlInterval, because that calculation is too heavy for every sample.
    [[nodiscard]] bool areToneKnobsMoving() const noexcept;
    void advanceToneKnobs() noexcept;
    void applyToneKnobs(Quality quality) noexcept;

    std::vector<Channel> channels;
    QualityFade qualityFade;

    SmoothedValue volumeGain;
    SmoothedValue masterGain;
    SmoothedValue bassPosition;
    SmoothedValue midPosition;
    SmoothedValue treblePosition;
    SmoothedValue presencePosition;
    int samplesUntilControl = 0;
};

} // namespace valtor::engine
