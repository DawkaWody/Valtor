#pragma once

#include "engine/dsp/PitchTimeStretcher.h"
#include "model/session/Session.h"
#include "standalone/practice/BackingTrack.h"
#include "standalone/practice/TrackReader.h"

#include <array>
#include <cstdint>
#include <vector>

namespace valtor::standalone {

/// How a track is changed while it plays.
struct TrackTuning {
    static constexpr int normalSpeed = model::BackingTrack::normalSpeed;
    static constexpr int lowestSpeed = model::BackingTrack::lowestSpeed;
    static constexpr int highestSpeed = model::BackingTrack::highestSpeed;
    static constexpr int largestShift = model::BackingTrack::largestShift;

    /// Of the speed of the recording. Whole numbers keep a loop from drifting.
    int speedPercent = normalSpeed;
    int semitones = 0;

    [[nodiscard]] bool isNormal() const noexcept {
        return speedPercent == normalSpeed && semitones == 0;
    }

    bool operator==(const TrackTuning&) const = default;
};

/// Reads a track at another speed or pitch. Used by the audio thread only.
///
/// Changing speed and pitch delays the sound. To make up for that, this object reads
/// ahead in the track, through jumps at the end of a loop as well. It also has to work
/// for a moment before the first frame comes out, see prepareAhead().
class StretchedReader {
public:
    /// Allocates. The track must outlive this object.
    explicit StretchedReader(const BackingTrack& trackToRead);

    /// Begins to work towards playing from this position.
    void start(std::int64_t position, TrackLoop loop, TrackTuning tuning) noexcept;

    /// The frames to work through after start().
    [[nodiscard]] int delay() const noexcept;

    /// How many of them are left before the first one can be heard.
    [[nodiscard]] int framesUntilReady() const noexcept;

    /// Works through some of them.
    void prepareAhead(int maximumFrames) noexcept;

    /// Only when no frames are left until ready.
    [[nodiscard]] BackingTrack::Frame next() noexcept;

    /// Is heard after a short moment.
    void setTuning(TrackTuning newTuning) noexcept;

    /// Returns false, and changes nothing, if this comes too late because sound beyond
    /// the change has been read. The reader must then start again.
    [[nodiscard]] bool setLoop(TrackLoop newLoop) noexcept;

    /// The place in the track that is heard after this many further frames, which may
    /// not be more than a few hundredths of a second.
    [[nodiscard]] std::int64_t positionAfter(int numFrames) const noexcept;

private:
    static constexpr int chunkLength = 32;

    /// Reads part of the sound before the start, and hands it over once it is complete.
    void readHistory(int maximumFrames) noexcept;
    void work(int numFrames) noexcept;
    void readInto(std::size_t index) noexcept;
    /// Which of the frames read is heard after this many further frames.
    [[nodiscard]] std::int64_t inputAfter(int numFrames) const noexcept;
    [[nodiscard]] std::size_t wrapped(std::int64_t index) const noexcept;

    TrackReader reader;
    engine::PitchTimeStretcher stretcher;
    TrackTuning tuning;
    TrackLoop loop;
    std::int64_t startPosition = 0;
    /// What is still missing of the sound before the start.
    int historyLeft = 0;

    std::array<std::vector<float>, 2> input;
    std::array<std::array<float, chunkLength>, 2> output{};
    int outputLength = 0;
    int outputIndex = 0;

    /// Counted since the start. Input that is due in hundredths of a frame.
    std::int64_t numRead = 0;
    std::int64_t numWorked = 0;
    int inputRemainder = 0;
    /// The place in the track of each frame read, and the frame read that each output
    /// frame was made from. Only the latest are kept.
    std::vector<std::int64_t> placeOfInput;
    std::vector<std::int64_t> inputOfOutput;
};

} // namespace valtor::standalone
