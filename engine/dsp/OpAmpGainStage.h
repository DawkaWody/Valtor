#pragma once

#include <array>

namespace valtor::engine {

/// Part values of a non-inverting op-amp stage with two paths to ground.
struct OpAmpGainParts {
    /// A resistor and a capacitor in series. Together with the feedback resistor,
    /// each path adds gain above the frequency set by its own two parts.
    struct GroundPath {
        double ohms;
        double farads;
    };

    std::array<GroundPath, 2> groundPaths;
    /// The frequency up to which the op-amp has any gain of its own.
    double gainBandwidthHertz;
    /// The fastest that the output can move.
    double voltsPerSecond;
    /// The furthest that the output gets from the middle of the supply.
    double maximumVolts;
};

/// Non-inverting stage around a slow op-amp, for one channel.
///
/// At high gain the op-amp runs out of speed. It loses treble, turns steep edges
/// into slopes, and hits the limits of its supply. The feedback network is linear,
/// so the backward Euler method gives each new voltage without any searching.
class OpAmpGainStage {
public:
    explicit OpAmpGainStage(const OpAmpGainParts& stageParts) noexcept;

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// The feedback resistor, which sets the gain. Safe to move while playing.
    void setFeedbackOhms(double ohms) noexcept;

    /// Takes and returns volts.
    [[nodiscard]] double process(double inputVolts) noexcept;

private:
    struct GroundPathState {
        double conductance = 0.0;
        double voltsPerAmpere = 0.0;
        double capacitorVolts = 0.0;
    };

    OpAmpGainParts parts;
    std::array<GroundPathState, 2> paths;
    double feedbackConductance = 1.0;
    /// Share of the output voltage that arrives at the inverting input at once.
    double feedbackShare = 1.0;
    double ohmsAtInput = 1.0;
    double openLoopStep = 0.0;
    double largestStep = 0.0;
    double outputVolts = 0.0;
};

} // namespace valtor::engine
