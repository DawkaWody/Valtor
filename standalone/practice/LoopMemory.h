#pragma once

#include "standalone/practice/StereoFrame.h"

#include <array>
#include <span>
#include <vector>

namespace valtor::standalone {

/// The sound of a loop, with the version from before the last overdub.
///
/// Copying a whole loop at once would take too long on the audio thread. So the
/// copy for a new layer grows a little in every block, always ahead of the place
/// that plays, and the version before stays complete.
class LoopMemory {
public:
    /// Reserves the memory. A loop is kept if the size stays the same.
    void prepare(int maximumFrames);

    // Everything below runs on the audio thread.
    [[nodiscard]] int capacity() const noexcept { return static_cast<int>(versions[0].size()); }

    /// Frames recorded so far, or the length of the finished loop.
    [[nodiscard]] int length() const noexcept { return loopLength; }

    /// Forgets everything and begins a new loop.
    void begin() noexcept;

    /// Records the next frame, unless the memory is full.
    void append(const StereoFrame& frame) noexcept;

    /// Cuts the loop to its final length. Its end fades into the sound from just
    /// before the start, so that it leads into the start without a click.
    void finish(int finalLength, std::span<const StereoFrame> beforeStart) noexcept;

    [[nodiscard]] StereoFrame read(int position) const noexcept;

    /// Whether a layer could start here now. After the last one began, this may take
    /// a moment.
    [[nodiscard]] bool canStartLayer(int position) const noexcept;

    /// Starts a layer that can be undone. It continues the last one if that began
    /// only a moment ago.
    void startLayer(int position) noexcept;

    /// Adds sound to the layer.
    void add(int position, const StereoFrame& frame) noexcept;

    [[nodiscard]] bool hasLayer() const noexcept { return isLayered; }

    /// Goes back to the loop without the last layer.
    void dropLayer() noexcept { isLayered = false; }

    /// The sound with the layer that was dropped last, until another one starts.
    [[nodiscard]] StereoFrame readDropped(int position) const noexcept;

    /// Continues the copy for a layer. Call it in every block.
    void copyAhead(int numSamples) noexcept;

private:
    [[nodiscard]] bool isCopied(int position) const noexcept;

    [[nodiscard]] bool isCopyComplete() const noexcept { return copiedLength >= loopLength; }

    /// The loop without its last layer, and with it.
    std::array<std::vector<StereoFrame>, 2> versions;
    std::size_t base = 0;
    int loopLength = 0;
    bool isLayered = false;
    int copyStart = 0;
    int copiedLength = 0;
};

} // namespace valtor::standalone
