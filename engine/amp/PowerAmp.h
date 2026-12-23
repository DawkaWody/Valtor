#pragma once

#include "engine/dsp/LookupCurve.h"
#include "engine/dsp/OnePoleHighPass.h"

namespace valtor::engine {

/// Output of a pair of 6L6 power tubes working in opposite directions, for every
/// grid voltage. Full power is 1. Being symmetrical, it makes odd harmonics only.
///
/// The tubes follow Norman Koren's pentode equation ("Improved vacuum tube models
/// for SPICE simulations", 1996, https://www.normankoren.com/Audio/).
class PushPullCurve {
public:
    /// Never create one on the audio thread.
    PushPullCurve();

    [[nodiscard]] double output(double gridVolts) const noexcept {
        return gridVolts < 0.0 ? -curve(-gridVolts) : curve(gridVolts);
    }

private:
    LookupCurve curve;
};

/// Push-pull tube power amp for one channel: presence, saturation, a supply that
/// sags under load, and an output transformer that blocks DC.
class PowerAmp {
public:
    /// The curve must outlive the amp.
    explicit PowerAmp(const PushPullCurve& pushPullCurve) noexcept;

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// 0 is flat and 1 the brightest. Presence comes before the tubes, so it
    /// fades as they saturate, like the feedback circuit of a real amp.
    void setPresence(double amount) noexcept;

    /// Takes volts at the power tube grids and returns 1 at full power.
    [[nodiscard]] double process(double gridVolts) noexcept {
        const double drive = gridVolts + presenceGain * highs.process(gridVolts);
        // All voltages in a tube circuit scale nearly together, so a weaker
        // supply makes the same curve smaller in both directions.
        const double supply = 1.0 - sagDepth * load;
        const double output = supply * curve->output(drive / supply);
        const double newLoad = output < 0.0 ? -output : output;
        load += (newLoad - load) * (newLoad > load ? sagAttack : sagRelease);
        return transformer.process(output);
    }

private:
    /// Part of the supply voltage lost at full power.
    static constexpr double sagDepth = 0.15;

    const PushPullCurve* curve;
    OnePoleHighPass highs;
    double presenceGain = 0.0;
    OnePoleHighPass transformer;
    double sagAttack = 0.0;
    double sagRelease = 0.0;
    double load = 0.0;
};

} // namespace valtor::engine
