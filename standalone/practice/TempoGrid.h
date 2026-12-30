#pragma once

namespace valtor::standalone {

/// Counts beats and bars in samples.
///
/// A beat is a whole number of samples. So beats, bars and loops of whole bars
/// never drift apart, however long they run. The tempo is off by less than
/// 0.006 % for it, about as much as the clock of a sound card.
class TempoGrid {
public:
    static constexpr double minimumTempo = 30.0;
    static constexpr double maximumTempo = 300.0;
    static constexpr int maximumBeatsPerBar = 12;

    /// Keeps the place within the beat.
    void set(double sampleRate, double beatsPerMinute, int newBeatsPerBar) noexcept;

    [[nodiscard]] int samplesPerBeat() const noexcept { return beatLength; }

    [[nodiscard]] int beatsPerBar() const noexcept { return beatCount; }

    [[nodiscard]] int samplesPerBar() const noexcept { return beatLength * beatCount; }

    /// Samples since the start of the bar.
    [[nodiscard]] int position() const noexcept { return beat * beatLength + sampleInBeat; }

    /// Any number, also below zero. Whole bars are left out.
    void setPosition(int samplesIntoBar) noexcept;

    /// From 0.
    [[nodiscard]] int currentBeat() const noexcept { return beat; }

    [[nodiscard]] bool isOnBeat() const noexcept { return sampleInBeat == 0; }

    /// Zero if a bar starts right now.
    [[nodiscard]] int samplesToNextBar() const noexcept;

    /// Moves on by one sample.
    void advance() noexcept;

private:
    int beatLength = 24000;
    int beatCount = 4;
    int beat = 0;
    int sampleInBeat = 0;
};

} // namespace valtor::standalone
