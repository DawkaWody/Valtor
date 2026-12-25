#pragma once

#include "engine/amp/HighGainPreamp.h"
#include "engine/amp/PowerAmp.h"
#include "engine/core/Unit.h"
#include "engine/dsp/OnePoleLowPass.h"
#include "engine/dsp/Oversampler.h"
#include "engine/dsp/QualityFade.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
#include <vector>

namespace valtor::engine {

/// A modern high-gain amp head without its speaker: four cascaded tube stages, tone
/// stack, master and push-pull power amp with presence and depth.
class ModernHighGainAmpUnit final : public Unit {
public:
    enum Parameter : int { gain, bass, mid, treble, presence, depth, master };

    ModernHighGainAmpUnit();

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void setQuality(Quality quality) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    /// Knobs that come between the parts of the circuit.
    struct Gains {
        double gain;
        double toPowerAmp;
    };

    /// The circuit for one channel in one quality.
    struct Circuit {
        Circuit(
            Quality quality, const HighGainTubes& tubes, const PushPullCurve& pushPullCurve
        ) noexcept;

        void prepare(double sampleRate) noexcept;
        void reset() noexcept;
        [[nodiscard]] double process(double input, const Gains& gains) noexcept;

        int factor;
        Oversampler oversampler;
        HighGainPreamp preamp;
        OnePoleLowPass lows;
        double depthGain = 0.0;
        PowerAmp powerAmp;
    };

    /// All circuits are ready, so that the quality can change while playing.
    struct Channel {
        Channel(const HighGainTubes& tubes, const PushPullCurve& pushPullCurve) noexcept;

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

    SmoothedValue preampGain;
    SmoothedValue masterGain;
    SmoothedValue bassPosition;
    SmoothedValue midPosition;
    SmoothedValue treblePosition;
    SmoothedValue presencePosition;
    SmoothedValue depthPosition;
    int samplesUntilControl = 0;
};

} // namespace valtor::engine
