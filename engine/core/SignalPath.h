#pragma once

#include "engine/analysis/PeakMeter.h"
#include "engine/analysis/SampleTap.h"
#include "engine/core/AudioBlock.h"
#include "engine/core/RigPlayer.h"
#include "engine/units/utility/LevelUnit.h"

namespace valtor::engine {

/// The full path from guitar input to output: input level, rig, output level.
class SignalPath {
public:
    /// Prepares the levels. The rig is prepared by its controller.
    void prepare(double sampleRate, int maximumBlockSize, int numOutputChannels);
    void reset() noexcept;

    void setInputLevel(float decibels) noexcept;
    void setOutputLevel(float decibels) noexcept;

    /// Processes in place. The first numInputChannels hold the input, which is
    /// averaged to mono, and every channel of the block receives the output.
    void process(AudioBlock block, int numInputChannels) noexcept;

    [[nodiscard]] int latencySamples() const noexcept;

    [[nodiscard]] RigPlayer& rig() noexcept { return rigPlayer; }

    [[nodiscard]] PeakMeter& inputMeter() noexcept { return inputPeak; }

    /// The mono sound before the rig, for the tuner.
    [[nodiscard]] const SampleTap& inputTap() const noexcept { return inputSamples; }

    [[nodiscard]] PeakMeter& outputMeter() noexcept { return outputPeak; }

private:
    LevelUnit inputLevel;
    RigPlayer rigPlayer;
    LevelUnit outputLevel;
    PeakMeter inputPeak;
    PeakMeter outputPeak;
    SampleTap inputSamples;
};

} // namespace valtor::engine
