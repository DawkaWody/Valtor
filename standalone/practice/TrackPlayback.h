#pragma once

#include "engine/dsp/RateConverter.h"
#include "standalone/practice/BackingTrack.h"
#include "standalone/practice/StretchedReader.h"
#include "standalone/practice/TrackReader.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

namespace valtor::standalone {

/// Plays one track at the device's sample rate. Everything that belongs to the
/// track lives here, so that a new track replaces it in one step.
///
/// At normal speed and pitch, the track is read directly and stays as it is.
/// Otherwise a StretchedReader changes it. That one needs a moment to begin, so when
/// something has to start elsewhere, what is heard goes on for about 30 ms while a
/// second reader gets ready, and then fades over to it. The new reader begins at the
/// place that has been reached by then, so that nothing gets out of time.
class TrackPlayback {
public:
    /// The end of a loop that reaches to the end of the track.
    static constexpr std::int64_t trackEnd = BackingTrack::maximumFrames;

    /// Allocates.
    explicit TrackPlayback(std::shared_ptr<const BackingTrack> trackToPlay);

    [[nodiscard]] const BackingTrack& track() const noexcept { return *sound; }

    /// Allocates. Never call this while the audio thread uses this object.
    void prepare(int deviceRate);

    /// Any thread. An empty loop turns looping off.
    void setLoop(TrackLoop loop) noexcept;

    /// Any thread.
    void setTuning(TrackTuning tuning) noexcept;

    /// Any thread. The audio thread follows with its next block.
    void seek(std::int64_t frame) noexcept { requested.store(frame, std::memory_order_relaxed); }

    /// Any thread. The place in the track that is heard.
    [[nodiscard]] std::int64_t position() const noexcept;

    /// Audio thread, before each block. Follows the functions above, and gets ready to
    /// play while nothing is heard.
    void update(bool isAudible, int numSamples) noexcept;

    /// Audio thread. Whether enough is decoded and worked out for a block.
    [[nodiscard]] bool canPlay(int numSamples) const noexcept;

    /// Audio thread. The next sample of both channels.
    [[nodiscard]] BackingTrack::Frame next() noexcept;

    /// Audio thread. Tells other threads where playing has come to.
    void publishPosition() noexcept;

    /// Audio thread. Whether the whole track has been played.
    [[nodiscard]] bool isAtEnd() const noexcept;

private:
    static constexpr std::int64_t nothing = -1;

    /// Reads the track directly, or with the stretched reader if there is one.
    using Source = StretchedReader*;

    struct Settings {
        TrackLoop loop;
        TrackTuning tuning;

        bool operator==(const Settings&) const = default;
    };

    [[nodiscard]] Settings wantedSettings() const noexcept;
    void updateSilently(const Settings& wanted, int numSamples) noexcept;
    void updateAudibly(const Settings& wanted) noexcept;
    void startAt(std::int64_t position) noexcept;
    void changeOver(std::int64_t seekPosition) noexcept;

    [[nodiscard]] bool isChangingOver() const noexcept { return isWaiting || fadeLeft > 0; }

    void start(Source source, std::int64_t position) noexcept;
    [[nodiscard]] BackingTrack::Frame read(Source source) noexcept;
    [[nodiscard]] std::int64_t heardAfter(int numFrames) const noexcept;
    /// The place that is heard, or about to be heard after a seek.
    [[nodiscard]] std::int64_t reached() const noexcept;
    [[nodiscard]] std::int64_t insideLoop(std::int64_t position) const noexcept;
    [[nodiscard]] bool isDecoded(std::int64_t position, int numSamples) const noexcept;
    [[nodiscard]] BackingTrack::Frame nextAtFileRate() noexcept;

    std::shared_ptr<const BackingTrack> sound;
    TrackReader direct;
    std::array<StretchedReader, 2> stretched;
    std::array<engine::RateConverter, 2> converters;
    int outputRate = 0;
    /// The frames that a new reader works through for each one that is heard.
    int workAhead;
    int fadeLength;

    /// What the sources follow now.
    Settings settings;
    Source current = nullptr;
    /// While changing over: first the source that gets ready, then the one that fades out.
    Source other = nullptr;
    bool isWaiting = false;
    int framesToWait = 0;
    int fadeLeft = 0;
    /// Where to start as soon as that part of the track is decoded.
    std::int64_t startPosition = 0;

    /// Start and end in one number, so that they always belong together.
    std::atomic<std::uint64_t> packedLoop{0};
    std::atomic<int> speedPercent{TrackTuning::normalSpeed};
    std::atomic<int> semitones{0};
    std::atomic<std::int64_t> requested{nothing};
    std::atomic<std::int64_t> published{0};
};

} // namespace valtor::standalone
