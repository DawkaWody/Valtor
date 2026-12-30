#pragma once

#include <array>
#include <optional>
#include <span>

namespace valtor::standalone {

/// Notices when a note begins after a quiet moment.
///
/// It compares the guitar with its own quietest level of the last half second.
/// So steady hum and hiss don't count, and neither do short crackles.
class NoteDetector {
public:
    /// Notes are recognised this much after their beginning at most.
    static constexpr double maximumLookBackSeconds = 0.05;

    void prepare(double sampleRate);

    /// Forgets a note that has begun already.
    void startListening() noexcept;

    /// Audio thread. Call it with all sound, also while no note is expected.
    /// Returns the beginning of a note, counted from the start of this block. It is
    /// usually below zero, because the note began in an earlier block.
    [[nodiscard]] std::optional<int> findNote(std::span<const float> guitar) noexcept;

private:
    void followBackground(float level) noexcept;
    /// Returns how many samples ago a note began, once that is certain.
    [[nodiscard]] std::optional<int> findOnset(float level) noexcept;

    static constexpr std::size_t numWindows = 20;

    std::array<float, numWindows> windowPeaks{};
    std::size_t currentWindow = 0;
    float windowPeak = 0.0F;
    int windowLength = 1;
    int samplesInWindow = 0;
    float background = 0.0F;

    int quietGap = 1;
    int longestRise = 1;
    int margin = 1;
    int confirmLength = 1;
    int crackleLength = 1;

    int samplesSinceSound = 0;
    int soundAge = 0;
    bool isCandidate = false;
    bool hasLasted = false;
    int candidateAge = 0;
    int riseLength = 0;
    float candidatePeak = 0.0F;
};

} // namespace valtor::standalone
