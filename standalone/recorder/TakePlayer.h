#pragma once

#include "engine/dsp/SmoothedValue.h"
#include "standalone/audio/AudioTool.h"
#include "standalone/recorder/AudioFifo.h"
#include "standalone/recorder/TakeReader.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <memory>
#include <optional>
#include <span>

namespace valtor::standalone {

/// Plays a take instead of the guitar: either its finished sound, or its dry guitar
/// through the rig as it is now. It comes after the recorder. A thread of its own reads
/// from the disk.
class TakePlayer final : public AudioTool, private juce::Thread {
public:
    enum class Mode { throughRig, asRecorded };

    TakePlayer();
    ~TakePlayer() override;

    /// Stops what plays now and starts this file once it has been opened.
    void play(const juce::File& file, Mode mode);

    /// Fades out. The guitar comes back.
    void stop();

    /// The same, but waits until the file is closed, so that it can be deleted.
    void stopAndClose();

    /// Takes effect at once, also while playing.
    void setLooping(bool shouldLoop);

    [[nodiscard]] bool isLooping() const { return looping.load(); }

    /// True from the call of play() until the end.
    [[nodiscard]] bool isPlaying() const { return playing.load(); }

    /// The place in the file that is heard now.
    [[nodiscard]] double positionSeconds() const;

    /// Whether the last file couldn't be read. Asking resets it.
    [[nodiscard]] bool takeFailure() { return hasFailed.exchange(false); }

    void prepare(double newSampleRate, int maximumBlockSize) override;
    void beforeRig(std::span<float> guitar) noexcept override;
    void afterRig(engine::AudioBlock output) noexcept override;

private:
    /// The disk thread leaves idle, and the audio thread goes back to it.
    enum class Stage { idle, playing, stopping };

    struct Request {
        juce::File file;
        Mode mode = Mode::throughRig;
    };

    void run() override;
    void open(const Request& request);
    void fill();
    void waitUntilSilent();
    void requestStop();
    /// Back to the guitar without a fade.
    void silence() noexcept;

    std::atomic<Stage> stage{Stage::idle};
    std::atomic<bool> playing{false};
    std::atomic<bool> looping{false};
    std::atomic<bool> hasFailed{false};
    std::atomic<double> deviceRate{0.0};
    std::atomic<juce::uint32> lastBlockMs{0};
    std::atomic<juce::int64> samplesPlayed{0};
    std::atomic<double> lengthSeconds{0.0};
    /// Whether the file has ended and the buffer holds the rest of it.
    std::atomic<bool> isAllRead{false};
    std::atomic<Mode> playedMode{Mode::throughRig};
    AudioFifo fifo;

    /// Guards the request and the change from idle to playing. Never used by the audio
    /// thread.
    juce::CriticalSection requestLock;
    bool isWanted = false;
    std::optional<Request> pending;

    // Disk thread.
    std::unique_ptr<TakeReader> reader;
    std::atomic<bool> isFileOpen{false};
    juce::AudioBuffer<float> chunk;

    // Audio thread, or prepare() while no audio runs.
    juce::AudioBuffer<float> block;
    /// 1 while the take is heard and 0 while the guitar is.
    engine::SmoothedValue mixBefore;
    engine::SmoothedValue mixAfter;
    bool isActive = false;
};

} // namespace valtor::standalone
