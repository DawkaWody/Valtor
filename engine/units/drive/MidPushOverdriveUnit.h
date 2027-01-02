#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "engine/dsp/DiodeSwitch.h"
#include "engine/dsp/FeedbackDiodeClipper.h"
#include "engine/dsp/OnePoleHighPass.h"
#include "engine/dsp/Oversampler.h"
#include "engine/dsp/QualityFade.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>
#include <vector>

namespace valtor::engine {

/// Overdrive that thins the bass before soft diode clipping and rolls off the
/// highs after it, so the middle stands out.
class MidPushOverdriveUnit final : public Unit {
public:
    enum Parameter : int { drive, tone, level, diodes };

    MidPushOverdriveUnit() noexcept;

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
        [[nodiscard]] double process(double input) noexcept;

        int factor;
        double oversampledRate = 0.0;
        Oversampler oversampler;
        FeedbackDiodeClipper clipper;
        Biquad toneFilter;
        OnePoleHighPass outputCapacitor;
    };

    /// All circuits are ready, so that the quality can change while playing.
    struct Channel {
        [[nodiscard]] Circuit& circuit(Quality quality) noexcept {
            return circuits[static_cast<std::size_t>(quality)];
        }

        std::array<Circuit, numQualities> circuits{
            Circuit{Quality::eco}, Circuit{Quality::normal}, Circuit{Quality::high}
        };
    };

    void applyTone(Quality quality) noexcept;
    void applyDiodes(Quality quality) noexcept;

    std::vector<Channel> channels;
    QualityFade qualityFade;

    SmoothedValue driveOhms;
    SmoothedValue levelGain;
    /// Advances once per control interval, because new filter coefficients are
    /// too heavy to calculate for every sample.
    SmoothedValue tonePosition;
    int samplesUntilControl = 0;
    DiodeSwitch diodeSwitch;
};

} // namespace valtor::engine
