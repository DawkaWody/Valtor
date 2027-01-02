#pragma once

#include "engine/amp/ColdClipper.h"
#include "engine/amp/ToneControls.h"
#include "engine/amp/TriodeCurve.h"
#include "engine/amp/TriodeStage.h"
#include "engine/amp/TubeTypes.h"
#include "engine/dsp/OnePoleHighPass.h"
#include "engine/dsp/OnePoleLowPass.h"

namespace valtor::engine {

/// The tubes of a HighGainPreamp. They never change, so all amps can share them.
struct HighGainTubes {
    /// Never create them on the audio thread.
    explicit HighGainTubes(PreampTube tube);

    TriodeCurve highGain;
    TriodeCurve middle;
    ColdClipper coldClipper;
};

/// Four cascaded tube stages and a tone stack for one channel, as in the lead
/// channels of modern high-gain amps.
///
/// Between the stages, small capacitors remove bass before it can distort into mud,
/// and resistors with the capacitance of the next tube remove harsh highs. The tone
/// stack comes last, so it shapes the finished distortion.
class HighGainPreamp {
public:
    /// The tubes must outlive the preamp.
    HighGainPreamp(const HighGainTubes& tubes, ToneStackKind toneStackKind) noexcept;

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
        double value = inputTreble.process(firstStage.process(input));
        value = secondStage.process(value * firstDivider * gain);
        value = interstageBass.process(secondTreble.process(value * secondDivider));
        value = clipperTreble.process(coldClipper->process(value));
        value = lastStage.process(value * thirdDivider);
        return toneStack.process(value);
    }

private:
    /// Shares of the voltage that pass the resistors between two stages.
    static constexpr double firstDivider = 0.4;
    static constexpr double secondDivider = 0.68;
    static constexpr double thirdDivider = 0.6;

    TriodeStage firstStage;
    OnePoleLowPass inputTreble;
    TriodeStage secondStage;
    OnePoleLowPass secondTreble;
    OnePoleHighPass interstageBass;
    const ColdClipper* coldClipper;
    OnePoleLowPass clipperTreble;
    TriodeStage lastStage;
    ToneControls toneStack;
};

} // namespace valtor::engine
