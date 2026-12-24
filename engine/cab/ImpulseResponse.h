#pragma once

#include <optional>
#include <span>
#include <vector>

namespace valtor::engine {

/// The longest response used: 2048 samples at 48 kHz, about 43 ms. A close
/// microphone hears little but the room after that.
inline constexpr double maximumResponseSeconds = 2048.0 / 48000.0;

/// Converts sound to another sample rate with a windowed sinc filter. The first
/// output sample is at the same moment as the first input sample.
[[nodiscard]] std::vector<float>
resample(std::span<const float> samples, double sourceRate, double targetRate);

/// The frequencies at which loudness is judged: evenly spread over the octaves
/// of the main range of guitar.
[[nodiscard]] std::vector<double> loudnessFrequencies();

/// The power of a response at each of the loudness frequencies. Pink noise is
/// spread like music, with equal power in every octave, so the average is the
/// response's loudness squared.
[[nodiscard]] std::vector<double>
loudnessSpectrum(std::span<const float> response, double sampleRate);

/// Turns a recorded cabinet response into one that is ready for convolution at
/// the session's sample rate: without leading silence, at most
/// maximumResponseSeconds long, faded out, and as loud as other responses.
/// Gives an empty result if there is no usable sound for guitar in it.
/// Allocates and takes milliseconds, so never call it on the audio thread.
[[nodiscard]] std::optional<std::vector<float>>
makeImpulseResponse(std::span<const float> recording, double sourceRate, double sessionRate);

} // namespace valtor::engine
