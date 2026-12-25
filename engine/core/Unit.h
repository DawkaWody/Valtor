#pragma once

#include "engine/core/AudioBlock.h"
#include "engine/core/Quality.h"
#include "engine/core/UnitDescription.h"

#include <filesystem>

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

    /// Loads a file of the kind named in the description. Call it before
    /// prepare() and never while audio is running. Returns false and keeps the
    /// previous sound if the file is missing or unusable.
    [[nodiscard]] virtual bool loadFile(const std::filesystem::path& /*file*/) { return false; }

    /// Why the last call to loadFile() failed.
    [[nodiscard]] virtual FileProblem fileProblem() const noexcept {
        return FileProblem::unspecified;
    }

    /// What the loaded capture was made of, if the unit plays captures.
    [[nodiscard]] virtual CapturedGear capturedGear() const noexcept {
        return CapturedGear::unknown;
    }

    /// Gets the unit ready to play. Also resets it.
    virtual void prepare(const ProcessSpec& spec) = 0;

    /// Clears delay lines, envelopes and running parameter changes.
    virtual void reset() noexcept = 0;

    /// Sets a parameter by its position in the description. Values are clamped
    /// to the described range and changes must not cause clicks.
    virtual void setParameter(int index, float value) noexcept = 0;

    /// Chooses between processor time and a cleaner sound. Called before every
    /// block, and a change must not cause clicks or another delay. Units with
    /// nothing to gain from it ignore it.
    virtual void setQuality(Quality /*quality*/) noexcept {}

    /// Processes the audio in place. The block may have fewer channels than
    /// prepared, because the rig stays mono until a unit makes it stereo.
    virtual void process(AudioBlock block) noexcept = 0;

    /// Delay added by the unit, valid after prepare().
    [[nodiscard]] virtual int latencySamples() const noexcept { return 0; }
};

} // namespace valtor::engine
