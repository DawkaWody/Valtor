#pragma once

#include "standalone/practice/Metronome.h"
#include "standalone/practice/NoteDetector.h"

#include <atomic>
#include <optional>
#include <span>

namespace valtor::standalone {

/// Decides when a recording begins after the user has asked for it: at once,
/// after a count-in of whole bars, or with the first note.
///
/// Every tool that records owns one. In each call to beforeRig() it calls arm() if
/// the user has just pressed its button, and then always findStart(). The start may
/// be up to maximumLookBackSeconds before the block, so the tool needs a
/// RecentAudio at least that long.
class StartCue {
public:
    static constexpr double maximumLookBackSeconds = NoteDetector::maximumLookBackSeconds;
    static constexpr int maximumCountInBars = 4;

    /// The metronome clicks the count-in, even when it is off. It must outlive
    /// this object.
    explicit StartCue(Metronome& metronomeToUse)
        : metronome(metronomeToUse) {}

    // Interface thread. Both take effect when the cue is armed next.
    /// Zero starts at once.
    void setCountInBars(int bars) noexcept;

    void setStartOnFirstNote() noexcept { rule = firstNote; }

    /// Beats until the start during a count-in, otherwise zero.
    [[nodiscard]] int beatsLeft() const noexcept { return shownBeatsLeft; }

    /// Call this while no audio runs.
    void prepare(double sampleRate);

    // Audio thread.
    void arm() noexcept;
    void cancel() noexcept;

    [[nodiscard]] bool isArmed() const noexcept { return state != State::idle; }

    /// Returns the first sample to record, counted from the start of this block, and
    /// is no longer armed then.
    [[nodiscard]] std::optional<int> findStart(std::span<const float> guitar) noexcept;

private:
    enum class State { idle, startsNow, countsIn, waitsForNote };

    static constexpr int firstNote = -1;

    void beginCountIn(int bars) noexcept;
    [[nodiscard]] std::optional<int> countIn(int numSamples) noexcept;

    Metronome& metronome;
    NoteDetector detector;
    std::atomic<int> rule{0};
    std::atomic<int> shownBeatsLeft{0};
    State state = State::idle;
    int barLinesLeft = 0;
};

} // namespace valtor::standalone
