#pragma once

#include <optional>
#include <span>

namespace valtor::engine {

struct DetectedPitch {
    double frequency;
    /// How regular the sound is, from minimumPitchClarity to 1 for a perfectly
    /// steady tone.
    float clarity;
};

/// Pitches outside this range are not reported.
inline constexpr double lowestDetectedFrequency = 27.0;
inline constexpr double highestDetectedFrequency = 1400.0;
inline constexpr float minimumPitchClarity = 0.9F;

/// Finds the pitch of a single string of a guitar or bass, for a tuner. Silence
/// and noise give no result.
///
/// Looks at up to 0.2 seconds at the end of the samples. A frequency can only be
/// found if the samples contain at least two of its periods, so give 0.1 seconds
/// or more. Allocates, so it isn't for the audio thread.
///
/// Uses the McLeod Pitch Method: P. McLeod and G. Wyvill, "A Smarter Way to Find
/// Pitch", International Computer Music Conference, 2005. The period is then
/// measured over several repetitions, which makes it more precise.
[[nodiscard]] std::optional<DetectedPitch>
detectPitch(std::span<const float> samples, double sampleRate);

} // namespace valtor::engine
