#pragma once

#include "engine/dsp/DelayLine.h"
#include "engine/dsp/DelayTimeFade.h"
#include "engine/dsp/SmoothedValue.h"

#include <array>

namespace valtor::engine {

struct StereoSample {
    float left;
    float right;
};

/// The decaying tail of a reverb: eight delay lines that feed each other.
///
/// The structure and the filters that set the decay time follow J.-M. Jot and
/// A. Chaigne, "Digital delay networks for designing artificial reverberators"
/// (90th AES Convention, 1991, preprint 3030).
class FeedbackDelayNetwork {
public:
    static constexpr float minimumSize = 0.25F;
    static constexpr float maximumSize = 1.0F;

    void prepare(double newSampleRate);

    /// Clears the tail and jumps to the latest settings.
    void reset() noexcept;

    /// The length of the delay lines, from the minimum to the maximum size.
    void setSize(float size) noexcept { sizeFade.setTarget(size); }

    /// The time in which low notes fall by 60 dB.
    void setDecaySeconds(float seconds) noexcept;

    /// The decay time of treble as a share of that of low notes, above 0 and up to 1.
    void setTrebleDecayRatio(float ratio) noexcept;

    /// Returns only the reverb. Steady sound comes out about as loud as it went
    /// in, whatever the decay time.
    [[nodiscard]] StereoSample process(StereoSample input) noexcept;

private:
    static constexpr std::size_t numLines = 8;
    using LineValues = std::array<float, numLines>;

    /// A value that moves in a straight line between two updates.
    struct Ramp {
        float value = 0.0F;
        float step = 0.0F;

        void moveTo(float target) noexcept;

        [[nodiscard]] float next() noexcept {
            value += step;
            return value;
        }
    };

    struct Line {
        DelayLine memory;
        int previousLength = 2;
        int nextLength = 2;
        float modulationPhase = 0.0F;
        Ramp modulation;
        Ramp gain;
        Ramp damping;
        float dampingState = 0.0F;
    };

    /// The length of a line, or a value in between while the size changes.
    [[nodiscard]] double effectiveLength(const Line& line) const noexcept;
    [[nodiscard]] float readLine(Line& line) const noexcept;
    void updateLengths() noexcept;
    void updateRamps() noexcept;
    void updateDecay() noexcept;
    void updateModulation() noexcept;

    double sampleRate = 48000.0;
    float modulationDepth = 0.0F;
    std::array<Line, numLines> lines;
    Ramp inputGain;

    DelayTimeFade sizeFade{maximumSize};
    // Advanced once per update.
    SmoothedValue logDecaySeconds{0.0F};
    SmoothedValue trebleRatio{1.0F};
    int samplesUntilUpdate = 0;
    bool needsDecayUpdate = true;
};

} // namespace valtor::engine
