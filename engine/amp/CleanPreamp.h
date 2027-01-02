#pragma once

#include "engine/amp/ToneControls.h"
#include "engine/amp/TriodeCurve.h"
#include "engine/amp/TriodeStage.h"
#include "engine/amp/TubeTypes.h"

namespace valtor::engine {

/// The tube circuit that both stages of a CleanPreamp use. It never changes, so all amps
/// can share it.
struct CleanTubes {
    /// Never create it on the audio thread.
    explicit CleanTubes(PreampTube tube);

    TriodeCurve curve;
};

/// Two tube stages with the tone stack and the volume between them, for one channel, as
/// in 1960s American combos. Stays clean for long, because the tone stack lowers the
/// signal before the second tube.
class CleanPreamp {
public:
    /// The tubes must outlive the preamp.
    CleanPreamp(const CleanTubes& tubes, ToneStackKind toneStackKind) noexcept;

    /// Call setToneKnobs afterwards.
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// Knob positions from 0 to 1.
    void setToneKnobs(double treble, double mid, double bass) noexcept {
        toneStack.setKnobs(treble, mid, bass);
    }

    /// Takes volts at the input jack and the electrical position of the volume
    /// potentiometer, 0 to 1. Returns volts after the second tube.
    [[nodiscard]] double process(double input, double gain) noexcept {
        return secondStage.process(toneStack.process(inputStage.process(input)) * gain);
    }

private:
    TriodeStage inputStage;
    ToneControls toneStack;
    TriodeStage secondStage;
};

} // namespace valtor::engine
