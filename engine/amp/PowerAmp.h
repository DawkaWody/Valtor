#pragma once

#include "engine/amp/OutputTransformer.h"
#include "engine/amp/TubeTypes.h"
#include "engine/dsp/LookupCurve.h"
#include "engine/dsp/OnePoleHighPass.h"

#include <cstddef>
#include <vector>

namespace valtor::engine {

/// Amperes through a power tube for voltages measured from its cathode, by Norman Koren's
/// pentode equation (see PowerTubeModel).
[[nodiscard]] double powerTubePlateCurrent(
    const PowerTubeModel& tube, double screenVolts, double plateVolts, double gridVolts
);

/// Output of a pair of power tubes working in opposite directions, for every grid voltage
/// and bias. Full power of a pair of 6L6 is 1. Being symmetrical, it makes odd harmonics
/// only.
class PushPullCurve {
public:
    /// A bias between these positions is a mix of its neighbours.
    static constexpr std::size_t numBiasPositions = 5;
    static constexpr double normalBias = 0.5;

    /// Never create one on the audio thread.
    explicit PushPullCurve(PowerTube tube = PowerTube::tube6l6);

    /// The output at one bias, blended from the two nearest calculated positions.
    class AtBias {
    public:
        [[nodiscard]] double operator()(double gridVolts) const noexcept {
            return gridVolts < 0.0 ? -positive(-gridVolts) : positive(gridVolts);
        }

    private:
        friend class PushPullCurve;

        [[nodiscard]] double positive(double gridVolts) const noexcept {
            const double output = (*colder)(gridVolts);
            return warmerShare == 0.0 ? output
                                      : output + warmerShare * ((*warmer)(gridVolts)-output);
        }

        const LookupCurve* colder = nullptr;
        const LookupCurve* warmer = nullptr;
        double warmerShare = 0.0;
    };

    /// A bias of 0 is the coldest, where the tubes hand over to each other with a gap.
    /// At 1 both always conduct, which is the warmest. The curve must outlive the result.
    [[nodiscard]] AtBias at(double bias) const noexcept;

    [[nodiscard]] double output(double gridVolts, double bias = normalBias) const noexcept {
        return at(bias)(gridVolts);
    }

private:
    std::vector<LookupCurve> curves;
};

/// Push-pull tube power amp for one channel: presence, saturation, a supply that
/// sags under load, and an output transformer.
class PowerAmp {
public:
    /// The curve must outlive the amp.
    explicit PowerAmp(
        const PushPullCurve& pushPullCurve,
        TransformerKind transformerKind = TransformerKind::fullRange
    ) noexcept;

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// 0 is flat and 1 the brightest. Presence comes before the tubes, so it
    /// fades as they saturate, like the feedback circuit of a real amp.
    void setPresence(double amount) noexcept;

    /// From 0, the coldest, to 1, the hottest. See PushPullCurve.
    void setBias(double position) noexcept { curveAtBias = curve->at(position); }

    /// 0 is a supply that never gives way, 0.5 a normal one and 1 a weak one.
    void setSag(double amount) noexcept { sagDepth = amount * amount * maximumSagDepth; }

    /// Takes volts at the power tube grids and returns 1 at full power.
    [[nodiscard]] double process(double gridVolts) noexcept {
        const double drive = gridVolts + presenceGain * highs.process(gridVolts);
        // All voltages in a tube circuit scale nearly together, so a weaker
        // supply makes the same curve smaller in both directions.
        const double supply = 1.0 - sagDepth * load;
        const double output = supply * curveAtBias(drive / supply);
        const double newLoad = output < 0.0 ? -output : output;
        load += (newLoad - load) * (newLoad > load ? sagAttack : sagRelease);
        return transformer.process(output);
    }

private:
    /// Part of the supply voltage lost at full power with the weakest supply.
    static constexpr double maximumSagDepth = 0.6;

    const PushPullCurve* curve;
    PushPullCurve::AtBias curveAtBias;
    OnePoleHighPass highs;
    double presenceGain = 0.0;
    double sagDepth = 0.25 * maximumSagDepth;
    OutputTransformer transformer;
    double sagAttack = 0.0;
    double sagRelease = 0.0;
    double load = 0.0;
};

} // namespace valtor::engine
