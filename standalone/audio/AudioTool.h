#pragma once

#include "engine/core/AudioBlock.h"

#include <span>

namespace valtor::standalone {

/// Something that listens to or adds to the sound around the rig, such as a
/// recorder or a metronome.
class AudioTool {
public:
    AudioTool() = default;
    virtual ~AudioTool() = default;
    AudioTool(const AudioTool&) = delete;
    AudioTool& operator=(const AudioTool&) = delete;
    AudioTool(AudioTool&&) = delete;
    AudioTool& operator=(AudioTool&&) = delete;

    /// Called when a device starts, never during the two functions below.
    virtual void prepare(double sampleRate, int maximumBlockSize) = 0;

    /// Audio thread. Hears the guitar and may replace it.
    virtual void beforeRig(std::span<float> /*guitar*/) noexcept {}

    /// Audio thread. Hears the finished sound, always with as many samples as the
    /// call to beforeRig() just before, and may add to it.
    virtual void afterRig(engine::AudioBlock /*output*/) noexcept {}
};

} // namespace valtor::standalone
