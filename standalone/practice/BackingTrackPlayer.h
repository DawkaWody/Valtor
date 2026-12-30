#pragma once

#include "engine/dsp/SmoothedValue.h"
#include "standalone/audio/AudioTool.h"
#include "standalone/practice/TrackDecoder.h"
#include "standalone/practice/TrackPlayback.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace valtor::standalone {

/// What a session has to remember about the backing track.
struct BackingTrackState {
    static constexpr auto defaultVolumeDb =
        static_cast<float>(model::BackingTrack::defaultVolumeDb);

    /// Empty without a track.
    juce::File file{};
    double positionSeconds = 0.0;
    double loopStartSeconds = 0.0;
    /// Nothing means the end of the track.
    std::optional<double> loopEndSeconds{};
    bool isLooping = false;
    TrackTuning tuning{};
    float volumeDb = defaultVolumeDb;
};

/// Plays a file to practise with, on top of the finished sound of the rig.
///
/// Files are read by a thread of its own. The audio thread only sees sound that
/// is ready. All other functions belong to the interface thread, apart from the
/// ones of AudioTool.
class BackingTrackPlayer final : public AudioTool {
public:
    static constexpr auto lowestVolumeDb = static_cast<float>(model::BackingTrack::lowestVolumeDb);
    static constexpr auto highestVolumeDb =
        static_cast<float>(model::BackingTrack::highestVolumeDb);

    struct Status {
        /// The track that can be played, if any.
        juce::File file{};
        double lengthSeconds = 0.0;
        /// Set while a file is being opened, until it can be played.
        juce::File opening{};
        /// From 0 to 1. Playing works before all of a track is read.
        double loadedShare = 1.0;
        TrackProblem problem = TrackProblem::none;
        /// The file with the problem.
        juce::File problemFile{};
    };

    BackingTrackPlayer();
    ~BackingTrackPlayer() override;
    BackingTrackPlayer(const BackingTrackPlayer&) = delete;
    BackingTrackPlayer& operator=(const BackingTrackPlayer&) = delete;
    BackingTrackPlayer(BackingTrackPlayer&&) = delete;
    BackingTrackPlayer& operator=(BackingTrackPlayer&&) = delete;

    /// Starts reading a file and stops playing. The current track is kept if the
    /// file turns out to be unusable.
    void open(const juce::File& file);

    [[nodiscard]] Status status();

    void setPlaying(bool shouldPlay);

    [[nodiscard]] bool isPlaying() const { return playing; }

    void seek(double seconds);

    /// Moving one end of the loop past the other sends the other to the start or
    /// end of the track.
    void setLoopStart(double seconds);
    void setLoopEnd(double seconds);
    void setLooping(bool shouldLoop);
    void setVolume(float volumeDb);

    /// Changes the speed without the pitch and the pitch without the speed. A new track
    /// starts with both as they were recorded.
    void setTuning(TrackTuning tuning);

    /// Of the current track, or of the one that restore() is still opening.
    [[nodiscard]] BackingTrackState state() const;

    /// Opens the track of a session, or removes the current one if it has none.
    /// Never starts to play.
    void restore(const BackingTrackState& newState);

    /// Changes whenever the audio device asks for sound. It doesn't while the
    /// sound is off.
    [[nodiscard]] unsigned blocksPlayed() const { return blockCount; }

    void prepare(double sampleRate, int maximumBlockSize) override;
    void afterRig(engine::AudioBlock output) noexcept override;

private:
    static constexpr double fadeSeconds = 0.005;

    /// A file that is being read.
    struct Reading {
        TrackDecoder decoder;
        std::shared_ptr<BackingTrack> track;
        juce::File file;
    };

    // The reading thread.
    void readFiles();
    void openRequested(const BackingTrackState& wanted, std::unique_ptr<Reading>& reading);
    [[nodiscard]] bool readNext(Reading& reading);
    /// Returns false if another file was requested in the meantime.
    [[nodiscard]] bool install(const Reading& reading, const BackingTrackState& wanted);

    void requestFile(const BackingTrackState& wanted);
    void applyLoop();
    [[nodiscard]] double lengthSeconds() const;
    [[nodiscard]] std::int64_t toFrames(double seconds) const;
    void switchToPendingTrack() noexcept;

    /// Protects everything down to the empty line. The audio thread never takes it.
    mutable std::mutex mutex;
    std::condition_variable wake;
    /// What the reading thread should open next.
    std::optional<BackingTrackState> request;
    bool isClosing = false;
    int deviceRate = 0;
    /// The position in it is only used until the track opens.
    BackingTrackState current;
    TrackProblem problem = TrackProblem::none;
    juce::File problemFile;
    juce::File openingFile;
    /// The newest playback. Owned by one of the pointers below.
    TrackPlayback* latest = nullptr;

    // Each playback has one owner at a time: pending belongs to whoever takes it
    // out, active to the audio thread, and retired waits to be deleted by another
    // thread. Memory is therefore never freed on the audio thread.
    std::atomic<TrackPlayback*> pending{nullptr};
    std::atomic<TrackPlayback*> retired{nullptr};
    TrackPlayback* active = nullptr;

    std::atomic<bool> playing{false};
    std::atomic<float> volume;
    std::atomic<unsigned> blockCount{0};
    /// Used only by the audio thread and by prepare(), like the next one.
    engine::SmoothedValue gate{0.0F, fadeSeconds};
    engine::SmoothedValue gain;

    std::thread thread;
};

} // namespace valtor::standalone
