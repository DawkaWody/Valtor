#pragma once

#include "engine/amp/ToneControls.h"
#include "engine/amp/TriodeCurve.h"
#include "engine/amp/TriodeStage.h"
#include "engine/amp/TubeTypes.h"
#include "engine/dsp/OnePoleLowPass.h"

namespace valtor::engine {

/// The tube circuits of a CrunchPreamp. They never change, so all amps can share them.
struct CrunchTubes {
    /// Never create them on the audio thread.
    explicit CrunchTubes(PreampTube tube);

    TriodeCurve first;
    TriodeCurve second;
};

/// Two tube stages with the gain knob between them and the tone stack at the end, for one
/// channel, as in British heads from the late 1960s. With nothing but the gain knob in
/// front of it, the second tube is soon overdriven.
class CrunchPreamp {
public:
    /// The tubes must outlive the preamp.
    CrunchPreamp(const CrunchTubes& tubes, ToneStackKind toneStackKind) noexcept;

    /// Call setToneKnobs afterwards.
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// Knob positions from 0 to 1.
    void setToneKnobs(double treble, double mid, double bass) noexcept {
        toneStack.setKnobs(treble, mid, bass);
    }

    /// Takes volts at the input jack and the electrical position of the gain
    /// potentiometer, 0 to 1. Returns volts after the tone stack.
    [[nodiscard]] double process(double input, double gain) noexcept {
        const double value = firstTreble.process(firstStage.process(input));
        return toneStack.process(secondStage.process(value * divider * gain));
    }

private:
    /// Share of the voltage that passes the resistors between the two stages.
    static constexpr double divider = 0.5;

    TriodeStage firstStage;
    OnePoleLowPass firstTreble;
    TriodeStage secondStage;
    ToneControls toneStack;
};

} // namespace valtor::engine
