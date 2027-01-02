#pragma once

#include "engine/analysis/PeakMeter.h"
#include "standalone/audio/AudioTool.h"
#include "standalone/practice/RecentAudio.h"
#include "standalone/practice/StartCue.h"
#include "standalone/recorder/AudioFifo.h"
#include "standalone/recorder/TakeWriter.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <atomic>
#include <optional>
#include <span>

namespace valtor::standalone {

/// Records the guitar and the finished sound of the rig at the same time.
///
/// It must be the first tool, so that it hears the guitar before other tools change it
/// and the rig before they add to it. A thread of its own writes to the disk.
///
/// The files can come after the start: until then, the sound waits in memory. So nothing
/// is written for a recording that is cancelled during the count-in.
class TakeRecorder final : public AudioTool, private juce::Thread {
public:
    enum class EndReason {
        stopped,
        /// The audio device or the sound was turned off.
        audioStopped,
        diskFull,
        diskTooSlow,
        /// The files couldn't be made or written.
        writingFailed,
    };

    struct Result {
        EndReason reason = EndReason::stopped;
        double seconds = 0.0;
    };

    struct Options {
        /// Without any sound for so long, the recording ends.
        int patienceMs = 1000;
        TakeWriter::FreeSpace freeSpace = [](const juce::File& file) {
            return file.getBytesFreeOnVolume();
        };
    };

    /// The metronome clicks the count-in. It must outlive this object.
    explicit TakeRecorder(Metronome& metronome)
        : TakeRecorder(metronome, Options{}) {}

    TakeRecorder(Metronome& metronome, Options recorderOptions);
    ~TakeRecorder() override;

    /// How recordings start.
    [[nodiscard]] StartCue& startCue() { return cue; }

    /// Waits for the cue and then records. Does nothing while recording.
    void start(int rigLatencySamples);

    /// The delay of the rig when the recording begins. The finished sound is moved
    /// forward by it, so that both files play in time.
    void setRigLatency(int samples) { latency = std::max(0, samples); }

    /// Whether sound is recorded already and provideFiles() has to be called soon.
    [[nodiscard]] bool needsFiles() const;

    /// Says where the recording goes. Nothing means that there is no such place, which
    /// ends the recording.
    void provideFiles(std::optional<RecordingFiles> files);

    /// Ends the recording as soon as the delayed end of the sound has arrived, or stops
    /// waiting for the cue.
    void stop();

    /// Ends the recording at once. Only when no audio is running. Without files, the
    /// recording is lost.
    void finishWithoutAudio();

    /// True from start() until the files are finished.
    [[nodiscard]] bool isRecording() const { return stage.load() != Stage::idle; }

    /// Whether the cue hasn't come yet.
    [[nodiscard]] bool isWaiting() const { return stage.load() == Stage::waiting; }

    /// The result of a recording, once after it has ended.
    [[nodiscard]] std::optional<Result> takeResult();

    /// How long the recording is so far.
    [[nodiscard]] double seconds() const;

    /// Whether sound from the device has arrived lately.
    [[nodiscard]] bool isHearing() const;

    /// The rate of the device, or 0 before the first one has started.
    [[nodiscard]] double sampleRate() const { return deviceRate.load(); }

    /// The level of the guitar as the device sends it.
    [[nodiscard]] engine::PeakMeter& inputMeter() { return inputPeak; }

    void prepare(double newSampleRate, int maximumBlockSize) override;
    void beforeRig(std::span<float> guitar) noexcept override;
    void afterRig(engine::AudioBlock output) noexcept override;

private:
    /// start() leaves idle, and the disk thread goes back to it once the files are
    /// finished. In between, whoever notices a reason first ends the recording. The
    /// audio thread touches the buffers and counters only while recording or stopping.
    enum class Stage { idle, waiting, recording, stopping, ended };
    enum class Place { unknown, known, missing };

    static constexpr int noReasonYet = -1;

    void run() override;
    void record();
    [[nodiscard]] bool isFinished() const;
    void beginRecording(int start, int numSamples) noexcept;
    void pushDry(const float* samples, int numSamples) noexcept;
    /// Copies the newest frames to startSound.
    void collect(const RecentAudio& recent, int numFrames) noexcept;
    void writeReadySamples(TakeWriter& writer);
    void end(EndReason why) noexcept;
    [[nodiscard]] bool isActive() const;

    Options options;
    std::atomic<Stage> stage{Stage::idle};
    std::atomic<int> reason{noReasonYet};
    std::atomic<double> deviceRate{0.0};
    std::atomic<juce::uint32> lastHeardMs{0};
    std::atomic<bool> hasHeard{false};
    engine::PeakMeter inputPeak;

    AudioFifo dryFifo;
    AudioFifo wetFifo;
    std::atomic<juce::int64> samplesRecorded{0};

    std::atomic<int> latency{0};
    /// Published by the place.
    RecordingFiles destination;
    std::atomic<Place> place{Place::unknown};
    /// Set by start() while the disk thread is idle.
    double recordingRate = 0.0;

    // Audio thread, or prepare() while no audio runs, or start() while nothing is
    // recorded.
    StartCue cue;
    RecentAudio recentDry;
    RecentAudio recentWet;
    juce::AudioBuffer<float> startSound;
    int lookBack = 0;
    bool isBlockRecorded = false;
    bool hasBegun = false;
    /// The first sample of the finished sound to record, counted from the start of the
    /// next block. Below zero, it comes from recentWet.
    int wetStart = 0;
    juce::int64 numDry = 0;
    juce::int64 numWet = 0;

    // Disk thread.
    juce::AudioBuffer<float> chunk;
    juce::CriticalSection resultLock;
    std::optional<Result> result;
};

} // namespace valtor::standalone
