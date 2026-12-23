#pragma once

#include "engine/core/Unit.h"
#include "engine/dsp/Biquad.h"
#include "engine/dsp/FeedbackDiodeClipper.h"
#include "engine/dsp/OnePoleHighPass.h"
#include "engine/dsp/Oversampler.h"
#include "engine/dsp/SmoothedValue.h"

#include <vector>

namespace valtor::engine {

/// Overdrive that thins the bass before soft diode clipping and rolls off the
/// highs after it, so the middle stands out.
class MidPushOverdriveUnit final : public Unit {
public:
    enum Parameter : int { drive, tone, level };

    MidPushOverdriveUnit() noexcept;

    [[nodiscard]] static const UnitDescription& staticDescription() noexcept;

    [[nodiscard]] const UnitDescription& description() const noexcept override;
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void setParameter(int index, float value) noexcept override;
    void process(AudioBlock block) noexcept override;

private:
    /// The circuit for one channel.
    struct Channel {
        Channel() noexcept;

        Oversampler oversampler;
        FeedbackDiodeClipper clipper;
        Biquad toneFilter;
        OnePoleHighPass outputCapacitor;
    };

    void applyTone() noexcept;

    std::vector<Channel> channels;
    double oversampledRate = 0.0;

    SmoothedValue driveOhms;
    SmoothedValue levelGain;
    /// Advances once per control interval, because new filter coefficients are
    /// too heavy to calculate for every sample.
    SmoothedValue tonePosition;
    int samplesUntilControl = 0;
};

} // namespace valtor::engine
