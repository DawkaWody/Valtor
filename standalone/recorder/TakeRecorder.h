#pragma once

#include "engine/analysis/PeakMeter.h"
#include "standalone/audio/AudioTool.h"
#include "standalone/recorder/AudioFifo.h"
#include "standalone/recorder/TakeWriter.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <optional>
#include <span>

namespace valtor::standalone {

/// Records the guitar and the finished sound of the rig at the same time.
///
/// It must be the first tool, so that it hears the guitar before other tools change it
/// and the rig before they add to it. A thread of its own writes to the disk.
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
        juce::uint32 patienceMs = 1000;
        TakeWriter::FreeSpace freeSpace = [](const juce::File& file) {
            return file.getBytesFreeOnVolume();
        };
    };

    TakeRecorder()
        : TakeRecorder(Options{}) {}

    explicit TakeRecorder(Options recorderOptions);
    ~TakeRecorder() override;

    /// Starts recording. The delay is that of the rig: the finished sound is moved
    /// forward by it, so that both files play in time. Does nothing while recording.
    void start(RecordingFiles files, int rigLatencySamples);

    /// Ends the recording as soon as the delayed end of the sound has arrived.
    void stop();

    /// Ends the recording at once. Only when no audio is running.
    void finishWithoutAudio();

    /// True until the files are finished.
    [[nodiscard]] bool isRecording() const { return stage.load() != Stage::idle; }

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
    enum class Stage { idle, opening, recording, stopping, ended };

    static constexpr int noReasonYet = -1;

    void run() override;
    void record();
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

    // Set by start() while the other threads are idle.
    RecordingFiles destination;
    int latency = 0;
    double recordingRate = 0.0;

    // Audio thread, or start() while nothing is recorded.
    bool isBlockRecorded = false;
    int wetSamplesToSkip = 0;
    juce::int64 numDry = 0;
    juce::int64 numWet = 0;

    // Disk thread.
    juce::AudioBuffer<float> chunk;
    juce::CriticalSection resultLock;
    std::optional<Result> result;
};

} // namespace valtor::standalone
