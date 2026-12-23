#pragma once

#include "engine/core/AudioBlock.h"
#include "engine/core/UnitDescription.h"

namespace valtor::engine {

struct ProcessSpec {
    double sampleRate;
    int maximumBlockSize;
    int numChannels;
};

/// Base class of every amp section, pedal and effect.
///
/// prepare() may allocate and is never called while audio is running.
/// All other processing functions run on the audio thread and are noexcept.
class Unit {
public:
    Unit() = default;
    virtual ~Unit() = default;
    Unit(const Unit&) = delete;
    Unit& operator=(const Unit&) = delete;
    Unit(Unit&&) = delete;
    Unit& operator=(Unit&&) = delete;

    [[nodiscard]] virtual const UnitDescription& description() const noexcept = 0;

    /// Gets the unit ready to play. Also resets it.
    virtual void prepare(const ProcessSpec& spec) = 0;

    /// Clears delay lines, envelopes and running parameter changes.
    virtual void reset() noexcept = 0;

    /// Sets a parameter by its position in the description. Values are clamped
    /// to the described range and changes must not cause clicks.
    virtual void setParameter(int index, float value) noexcept = 0;

    /// Processes the audio in place.
    virtual void process(AudioBlock block) noexcept = 0;

    /// Delay added by the unit, valid after prepare().
    [[nodiscard]] virtual int latencySamples() const noexcept { return 0; }
};

} // namespace valtor::engine
