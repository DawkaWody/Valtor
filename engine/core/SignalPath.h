#pragma once

#include "engine/analysis/PeakMeter.h"
#include "engine/core/AudioBlock.h"
#include "engine/units/utility/LevelUnit.h"

namespace valtor::engine {

/// The full path from guitar input to output. The rig graph will sit between
/// the input and output levels.
class SignalPath {
public:
    void prepare(double sampleRate, int maximumBlockSize, int numOutputChannels);
    void reset() noexcept;

    void setInputLevel(float decibels) noexcept;
    void setOutputLevel(float decibels) noexcept;

    /// Processes in place. The first numInputChannels hold the input, which is
    /// averaged to mono, and every channel of the block receives the output.
    void process(AudioBlock block, int numInputChannels) noexcept;

    [[nodiscard]] int latencySamples() const noexcept;

    [[nodiscard]] PeakMeter& inputMeter() noexcept { return inputPeak; }

    [[nodiscard]] PeakMeter& outputMeter() noexcept { return outputPeak; }

private:
    LevelUnit inputLevel;
    LevelUnit outputLevel;
    PeakMeter inputPeak;
    PeakMeter outputPeak;
};

} // namespace valtor::engine
