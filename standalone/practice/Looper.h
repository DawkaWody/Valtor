#pragma once

#include "engine/dsp/SmoothedValue.h"
#include "standalone/audio/AudioTool.h"
#include "standalone/practice/CommandQueue.h"
#include "standalone/practice/LoopMemory.h"
#include "standalone/practice/Metronome.h"
#include "standalone/practice/RecentAudio.h"
#include "standalone/practice/StartCue.h"

#include <atomic>
#include <optional>
#include <span>
#include <vector>

namespace valtor::standalone {

enum class LooperState { empty, waiting, recording, playing, overdubbing, stopped };

/// Repeats the finished sound and adds layers to it.
///
/// It must come after the recorder, before everything that shouldn't be repeated,
/// and before the metronome.
class Looper final : public AudioTool {
public:
    /// Both versions of the loop together take about 46 MB at 48 kHz, and more at
    /// higher sample rates.
    static constexpr double maximumSeconds = 60.0;
    static constexpr double minimumSeconds = 0.1;
    /// Silent at and below the minimum.
    static constexpr float minimumVolumeDb = -48.0F;
    static constexpr float maximumVolumeDb = 6.0F;

    enum class Command {
        /// The main button: record, then play, then switch overdubbing on and off.
        next,
        /// Stops, or plays a stopped loop from its start.
        stopOrPlay,
        /// Removes the last overdub, or brings back a loop that was cleared.
        undo,
        clear,
    };

    /// The metronome must outlive this object.
    explicit Looper(Metronome& metronomeToUse)
        : metronome(metronomeToUse)
        , cue(metronomeToUse) {}

    // Interface thread.
    void send(Command command) noexcept { commands.push(command); }

    void setVolumeDb(float volumeDb) noexcept;

    /// Whether a new loop becomes a whole number of bars long.
    void setWholeBars(bool shouldFit) noexcept { wholeBars = shouldFit; }

    /// How the recording of a loop starts.
    [[nodiscard]] StartCue& startCue() noexcept { return cue; }

    [[nodiscard]] LooperState state() const noexcept { return shownState; }

    [[nodiscard]] bool canUndo() const noexcept { return shownCanUndo; }

    /// The length of the loop, or of the recording so far.
    [[nodiscard]] double lengthSeconds() const noexcept { return shownLength; }

    [[nodiscard]] double positionSeconds() const noexcept { return shownPosition; }

    /// Changes all the time while the sound is on. Otherwise commands would wait.
    [[nodiscard]] unsigned blockCount() const noexcept { return shownBlocks; }

    /// Keeps a finished loop if the sample rate stays the same.
    void prepare(double newSampleRate, int maximumBlockSize) override;
    void beforeRig(std::span<float> guitar) noexcept override;
    void afterRig(engine::AudioBlock output) noexcept override;

private:
    static constexpr double playFadeSeconds = 0.003;
    static constexpr double overdubFadeSeconds = 0.005;

    void handleCommand() noexcept;
    void goToNext() noexcept;
    void stopOrPlay() noexcept;
    void undo() noexcept;
    void clear() noexcept;

    void beginRecording(int start, int numSamples) noexcept;
    void requestEnd(bool shouldStop) noexcept;
    void finishRecording() noexcept;
    void startPlaying(int fromPosition) noexcept;
    void stopPlaying() noexcept;
    void playSample(engine::AudioBlock output, std::size_t sample) noexcept;
    void moveOn() noexcept;
    void followGrid(int sampleInBlock) noexcept;

    [[nodiscard]] int longestLoop() const noexcept;
    [[nodiscard]] bool isSounding() const noexcept;
    [[nodiscard]] bool isFading() const noexcept;
    void show() noexcept;

    Metronome& metronome;
    StartCue cue;
    CommandQueue<Command> commands;
    std::atomic<float> volume{1.0F};
    std::atomic<bool> wholeBars{false};

    std::atomic<LooperState> shownState{LooperState::empty};
    std::atomic<bool> shownCanUndo{false};
    std::atomic<double> shownLength{0.0};
    std::atomic<double> shownPosition{0.0};
    std::atomic<unsigned> shownBlocks{0};

    double sampleRate = 0.0;
    LoopMemory memory;
    RecentAudio recent;
    std::vector<StereoFrame> beforeStart;
    LooperState current = LooperState::empty;
    std::optional<int> recordingStart;
    int position = 0;
    /// The length at which the recording ends.
    int endLength = 0;
    bool isEnding = false;
    bool stopsAtEnd = false;
    bool wasCleared = false;

    /// Zero if the loop doesn't consist of whole bars.
    int barLength = 0;
    bool fitsBars = false;
    /// The place in the bar at which the loop starts.
    int gridOffset = 0;

    engine::SmoothedValue volumeGain{1.0F};
    engine::SmoothedValue playGain{0.0F, playFadeSeconds};
    engine::SmoothedValue overdubGain{0.0F, overdubFadeSeconds};
    int undoFadeLength = 1;
    int undoFadeLeft = 0;
};

} // namespace valtor::standalone
