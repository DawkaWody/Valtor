#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace valtor::engine {

/// Sound read from a file. All channels have the same length.
struct WavAudio {
    double sampleRate = 0.0;
    std::vector<std::vector<float>> channels;
};

/// Larger files are refused. This is about 10 seconds of 32-bit stereo at
/// 192 kHz, far more than any cabinet response needs.
inline constexpr std::size_t maximumWavBytes = std::size_t{16} * 1024 * 1024;

/// Decodes a mono or stereo WAV file with 16, 24 or 32-bit integers or 32-bit
/// floats. The bytes are not trusted: anything damaged, truncated or unusual
/// gives an empty result.
[[nodiscard]] std::optional<WavAudio> decodeWav(std::span<const std::byte> bytes);

/// Reads and decodes a file. Never call it on the audio thread.
[[nodiscard]] std::optional<WavAudio> readWavFile(const std::filesystem::path& file);

} // namespace valtor::engine
