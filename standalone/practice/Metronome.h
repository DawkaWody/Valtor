#pragma once

#include "engine/dsp/SmoothedValue.h"
#include "standalone/audio/AudioTool.h"
#include "standalone/practice/TempoGrid.h"

#include <atomic>
#include <vector>

namespace valtor::standalone {

/// Clicks on every beat and keeps the time for the other tools.
///
/// It must be the last tool in the chain, so that no other tool records clicks.
/// Its beats move on in afterRig(). So in beforeRig(), and in afterRig() of the
/// tools before it, all tools see the grid at the first sample of the block.
class Metronome final : public AudioTool {
public:
    static constexpr double defaultTempo = 100.0;
    static constexpr int defaultBeatsPerBar = 4;
    /// Silent at and below the minimum.
    static constexpr float minimumVolumeDb = -48.0F;
    static constexpr float maximumVolumeDb = 0.0F;
    static constexpr float defaultVolumeDb = -12.0F;

    Metronome();

    // Interface thread.
    void setOn(bool shouldBeOn) noexcept { on = shouldBeOn; }

    [[nodiscard]] bool isOn() const noexcept { return on; }

    /// Tempo in beats per minute. Limited to what TempoGrid allows.
    void setTempo(double beatsPerMinute) noexcept;

    [[nodiscard]] double tempo() const noexcept { return wantedTempo; }

    void setBeatsPerBar(int beats) noexcept;

    [[nodiscard]] int beatsPerBar() const noexcept { return wantedBeatsPerBar; }

    void setVolumeDb(float volumeDb) noexcept;

    /// The beat that sounds now, from 0, or -1 while there are no clicks.
    [[nodiscard]] int soundingBeat() const noexcept { return shownBeat; }

    // Audio thread, for tools before this one.
    [[nodiscard]] const TempoGrid& grid() const noexcept { return tempoGrid; }

    /// Whether something follows the beats already, so they should stay in place.
    [[nodiscard]] bool isGridInUse() const noexcept { return isPlaying || isHeld; }

    /// Keeps the beats in place although nothing clicks.
    void holdGrid(bool shouldHold) noexcept { isHeld = shouldHold; }

    /// Moves the beats, so that the given sample of this block has the given place
    /// in its bar.
    void setGridPosition(int samplesIntoBar, int sampleInBlock) noexcept;

    /// Clicks on the beats before the given sample of this block, even when off.
    void clickBefore(int sampleInBlock) noexcept;

    void prepare(double newSampleRate, int maximumBlockSize) override;
    void afterRig(engine::AudioBlock output) noexcept override;

private:
    void startClick() noexcept;
    [[nodiscard]] float nextClickSample() noexcept;

    std::atomic<bool> on{false};
    std::atomic<double> wantedTempo{defaultTempo};
    std::atomic<int> wantedBeatsPerBar{defaultBeatsPerBar};
    std::atomic<float> volume;
    std::atomic<int> shownBeat{-1};

    double sampleRate = 48000.0;
    TempoGrid tempoGrid;
    bool isPlaying = false;
    bool isHeld = false;
    int requestedClickEnd = 0;
    engine::SmoothedValue gain{0.0F};
    std::vector<float> beatSound;
    std::vector<float> accentSound;
    const std::vector<float>* sound = nullptr;
    std::size_t soundPosition = 0;
};

} // namespace valtor::standalone
