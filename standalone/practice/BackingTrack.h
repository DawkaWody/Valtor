#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace valtor::standalone {

/// The sound of a decoded file, in stereo at the file's own sample rate.
///
/// One thread adds sound while the audio thread already plays what is there. A
/// whole file in memory makes every jump and loop immediate.
class BackingTrack {
public:
    /// One sample of the left and right channel.
    using Frame = std::array<float, 2>;

    /// 46 minutes at 48 kHz, which take 1 GiB.
    static constexpr std::int64_t maximumFrames = 134'217'728;

    /// The length is only an estimate until finish() is called.
    BackingTrack(int framesPerSecond, std::int64_t expectedLength);

    [[nodiscard]] int sampleRate() const noexcept { return rate; }

    /// Loading thread. Returns false, and adds nothing, if the track is full.
    /// Throws std::bad_alloc if there is no memory left.
    [[nodiscard]] bool append(std::span<const float> left, std::span<const float> right);

    /// Loading thread. What was added so far is the whole track.
    void finish() noexcept;

    [[nodiscard]] bool isFinished() const noexcept {
        return finished.load(std::memory_order_acquire);
    }

    [[nodiscard]] std::int64_t length() const noexcept {
        return isFinished() ? numReady() : expected;
    }

    /// Frames that can be read now.
    [[nodiscard]] std::int64_t numReady() const noexcept {
        return ready.load(std::memory_order_acquire);
    }

    /// Silence outside the frames that are ready.
    [[nodiscard]] Frame frame(std::int64_t index) const noexcept;

private:
    static constexpr std::int64_t blockLength = 32'768;
    using Block = std::array<Frame, static_cast<std::size_t>(blockLength)>;

    int rate;
    std::int64_t expected;
    /// Has its final size from the start. A block is only read once some of its
    /// frames are ready.
    std::vector<std::unique_ptr<Block>> blocks;
    std::atomic<std::int64_t> ready{0};
    std::atomic<bool> finished{false};
};

} // namespace valtor::standalone
