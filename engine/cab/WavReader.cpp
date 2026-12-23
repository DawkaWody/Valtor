#include "engine/cab/WavReader.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <string_view>
#include <system_error>

namespace valtor::engine {

namespace {

using Bytes = std::span<const std::byte>;

constexpr std::size_t riffHeaderSize = 12;
constexpr std::size_t chunkHeaderSize = 8;
constexpr std::size_t basicFormatSize = 16;
constexpr std::size_t extensibleFormatSize = 40;
constexpr std::size_t subFormatPosition = 24;

constexpr std::uint32_t integerFormat = 1;
constexpr std::uint32_t floatFormat = 3;
constexpr std::uint32_t extensibleFormat = 0xFFFE;

constexpr std::uint32_t minimumSampleRate = 8000;
constexpr std::uint32_t maximumSampleRate = 384000;

struct SampleFormat {
    bool isFloat;
    std::size_t numChannels;
    std::size_t bytesPerSample;
    std::uint32_t sampleRate;
};

/// Reads a little-endian number of up to four bytes. The caller checks the size.
std::uint32_t readNumber(Bytes bytes, std::size_t position, std::size_t size) {
    std::uint32_t result = 0;
    for (std::size_t i = 0; i < size; ++i) {
        result |= std::to_integer<std::uint32_t>(bytes[position + i]) << (8 * i);
    }
    return result;
}

bool hasText(Bytes bytes, std::size_t position, std::string_view text) {
    return std::ranges::equal(bytes.subspan(position, text.size()), text, {}, {}, [](char letter) {
        return static_cast<std::byte>(letter);
    });
}

std::optional<SampleFormat> readFormat(Bytes chunk) {
    if (chunk.size() < basicFormatSize) {
        return std::nullopt;
    }
    auto encoding = readNumber(chunk, 0, 2);
    const auto numChannels = readNumber(chunk, 2, 2);
    const auto sampleRate = readNumber(chunk, 4, 4);
    const auto bytesPerFrame = readNumber(chunk, 12, 2);
    const auto bitsPerSample = readNumber(chunk, 14, 2);

    if (encoding == extensibleFormat) {
        if (chunk.size() < extensibleFormatSize) {
            return std::nullopt;
        }
        encoding = readNumber(chunk, subFormatPosition, 2);
    }
    const bool isFloat = encoding == floatFormat && bitsPerSample == 32;
    const bool isInteger = encoding == integerFormat &&
                           (bitsPerSample == 16 || bitsPerSample == 24 || bitsPerSample == 32);
    const bool isSupported = (isFloat || isInteger) && (numChannels == 1 || numChannels == 2) &&
                             sampleRate >= minimumSampleRate && sampleRate <= maximumSampleRate &&
                             bytesPerFrame == numChannels * bitsPerSample / 8;
    if (!isSupported) {
        return std::nullopt;
    }
    return SampleFormat{
        .isFloat = isFloat,
        .numChannels = numChannels,
        .bytesPerSample = bitsPerSample / 8,
        .sampleRate = sampleRate,
    };
}

float readSample(Bytes data, std::size_t position, const SampleFormat& format) {
    const auto bits = readNumber(data, position, format.bytesPerSample);
    if (format.isFloat) {
        return std::bit_cast<float>(bits);
    }
    // Moving the sample to the top of 32 bits gives every size the same sign and range.
    constexpr float fullScale = 2147483648.0F;
    const auto aligned = std::bit_cast<std::int32_t>(bits << (32 - 8 * format.bytesPerSample));
    return static_cast<float>(aligned) / fullScale;
}

std::optional<WavAudio> readSamples(Bytes data, const SampleFormat& format) {
    const auto bytesPerFrame = format.numChannels * format.bytesPerSample;
    const auto numFrames = data.size() / bytesPerFrame;
    if (numFrames == 0) {
        return std::nullopt;
    }
    WavAudio audio{.sampleRate = static_cast<double>(format.sampleRate), .channels = {}};
    audio.channels.assign(format.numChannels, std::vector<float>(numFrames));
    for (std::size_t frame = 0; frame < numFrames; ++frame) {
        for (std::size_t channel = 0; channel < format.numChannels; ++channel) {
            const auto position = frame * bytesPerFrame + channel * format.bytesPerSample;
            const float sample = readSample(data, position, format);
            if (!std::isfinite(sample)) {
                return std::nullopt;
            }
            audio.channels[channel][frame] = sample;
        }
    }
    return audio;
}

} // namespace

std::optional<WavAudio> decodeWav(std::span<const std::byte> bytes) {
    const bool isWav = bytes.size() >= riffHeaderSize && bytes.size() <= maximumWavBytes &&
                       hasText(bytes, 0, "RIFF") && hasText(bytes, 8, "WAVE");
    if (!isWav) {
        return std::nullopt;
    }

    std::optional<SampleFormat> format;
    auto rest = bytes.subspan(riffHeaderSize);
    while (rest.size() >= chunkHeaderSize) {
        const std::size_t size = readNumber(rest, 4, 4);
        if (size > rest.size() - chunkHeaderSize) {
            return std::nullopt;
        }
        const auto chunk = rest.subspan(chunkHeaderSize, size);
        if (hasText(rest, 0, "fmt ")) {
            format = readFormat(chunk);
            if (!format) {
                return std::nullopt;
            }
        } else if (hasText(rest, 0, "data")) {
            return format ? readSamples(chunk, *format) : std::nullopt;
        }
        // Chunks start at even positions. The last one may lack its filler byte.
        const auto paddedSize = chunkHeaderSize + size + size % 2;
        rest = rest.subspan(std::min(paddedSize, rest.size()));
    }
    return std::nullopt;
}

std::optional<WavAudio> readWavFile(const std::filesystem::path& file) {
    // Opening something like a named pipe could wait forever.
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) {
        return std::nullopt;
    }
    const auto size = std::filesystem::file_size(file, error);
    if (error || size > maximumWavBytes) {
        return std::nullopt;
    }
    std::vector<char> content(static_cast<std::size_t>(size));
    std::ifstream stream{file, std::ios::binary};
    if (!stream.read(content.data(), static_cast<std::streamsize>(content.size()))) {
        return std::nullopt;
    }
    return decodeWav(std::as_bytes(std::span{content}));
}

} // namespace valtor::engine
