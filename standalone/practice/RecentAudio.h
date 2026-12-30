#pragma once

#include "standalone/practice/StereoFrame.h"

#include <vector>

namespace valtor::standalone {

/// Remembers the last moments of a sound, so that a recording can begin a little
/// before the moment in which it was started.
class RecentAudio {
public:
    /// Reserves the memory and starts with silence.
    void prepare(int maximumFrames);

    /// Audio thread.
    void push(engine::AudioBlock audio) noexcept;

    /// Audio thread. One is the newest frame. Older ones than the maximum are
    /// silent.
    [[nodiscard]] StereoFrame framesAgo(int age) const noexcept;

private:
    std::vector<StereoFrame> frames;
    std::size_t next = 0;
};

} // namespace valtor::standalone
