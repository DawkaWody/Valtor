#pragma once

#include "engine/dsp/RateConverter.h"
#include "standalone/practice/BackingTrack.h"
#include "standalone/practice/TrackReader.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

namespace valtor::standalone {

/// Plays one track at the device's sample rate. Everything that belongs to the
/// track lives here, so that a new track replaces it in one step.
class TrackPlayback {
public:
    /// The end of a loop that reaches to the end of the track.
    static constexpr std::int64_t trackEnd = BackingTrack::maximumFrames;

    explicit TrackPlayback(std::shared_ptr<const BackingTrack> trackToPlay);

    [[nodiscard]] const BackingTrack& track() const noexcept { return *sound; }

    /// Allocates. Never call this while the audio thread uses this object.
    void prepare(int deviceRate);

    /// Any thread. An empty loop turns looping off.
    void setLoop(TrackLoop loop) noexcept;

    /// Any thread. The audio thread follows with its next block.
    void seek(std::int64_t frame) noexcept { requested.store(frame, std::memory_order_relaxed); }

    /// Any thread.
    [[nodiscard]] std::int64_t position() const noexcept;

    /// Audio thread, before each block. Follows seek() and setLoop().
    void update(bool isAudible) noexcept;

    /// Audio thread. Whether enough of the track is decoded for a block.
    [[nodiscard]] bool canPlay(int numSamples) const noexcept;

    /// Audio thread. The next sample of both channels.
    [[nodiscard]] BackingTrack::Frame next() noexcept;

    /// Audio thread. Tells other threads where playing has come to.
    void publishPosition() noexcept;

    /// Audio thread. Whether the whole track has been played.
    [[nodiscard]] bool isAtEnd() const noexcept;

private:
    static constexpr std::int64_t nothing = -1;

    [[nodiscard]] BackingTrack::Frame nextAtFileRate() noexcept;

    std::shared_ptr<const BackingTrack> sound;
    TrackReader reader;
    std::array<engine::RateConverter, 2> converters;
    int outputRate = 0;

    /// Start and end in one number, so that they always belong together.
    std::atomic<std::uint64_t> packedLoop{0};
    std::atomic<std::int64_t> requested{nothing};
    std::atomic<std::int64_t> published{0};
};

} // namespace valtor::standalone
