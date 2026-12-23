#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace valtor::tests {

/// Writes WAV files byte by byte, so that tests can also make damaged ones.
class WavBuilder {
public:
    struct Format {
        std::uint32_t encoding = 3;
        std::uint32_t numChannels = 1;
        std::uint32_t sampleRate = 48000;
        std::uint32_t bitsPerSample = 32;
    };

    static constexpr std::uint32_t integerEncoding = 1;
    static constexpr std::uint32_t floatEncoding = 3;
    static constexpr std::uint32_t extensibleEncoding = 0xFFFE;

    WavBuilder() {
        text("RIFF");
        number(0, 4); // The reader ignores this size, because many programs get it wrong.
        text("WAVE");
    }

    WavBuilder& text(std::string_view letters) {
        for (const char letter : letters) {
            content.push_back(static_cast<std::byte>(letter));
        }
        return *this;
    }

    WavBuilder& number(std::uint32_t value, int numBytes) {
        for (int i = 0; i < numBytes; ++i) {
            content.push_back(
                static_cast<std::byte>(value >> (8U * static_cast<unsigned>(i)) & 0xFFU)
            );
        }
        return *this;
    }

    WavBuilder& chunkHeader(std::string_view id, std::size_t size) {
        return text(id).number(static_cast<std::uint32_t>(size), 4);
    }

    WavBuilder& format(const Format& format) {
        chunkHeader("fmt ", 16);
        return formatFields(format);
    }

    /// The longer format chunk, which names the real encoding at its end.
    WavBuilder& extensibleFormat(Format format) {
        const auto realEncoding = format.encoding;
        format.encoding = extensibleEncoding;
        chunkHeader("fmt ", 40);
        formatFields(format);
        number(22, 2).number(format.bitsPerSample, 2).number(0, 4).number(realEncoding, 2);
        return text(
            std::string_view{"\x00\x00\x00\x00\x10\x00\x80\x00\x00\xAA\x00\x38\x9B\x71", 14}
        );
    }

    WavBuilder& floatData(std::span<const float> samples) {
        chunkHeader("data", samples.size() * sizeof(float));
        for (const float sample : samples) {
            number(std::bit_cast<std::uint32_t>(sample), 4);
        }
        return *this;
    }

    [[nodiscard]] const std::vector<std::byte>& bytes() const { return content; }

    void writeTo(const std::filesystem::path& file) const {
        std::ofstream stream{file, std::ios::binary};
        for (const std::byte value : content) {
            stream.put(static_cast<char>(value));
        }
    }

private:
    WavBuilder& formatFields(const Format& format) {
        const auto bytesPerFrame = format.numChannels * format.bitsPerSample / 8;
        number(format.encoding, 2).number(format.numChannels, 2).number(format.sampleRate, 4);
        number(format.sampleRate * bytesPerFrame, 4);
        return number(bytesPerFrame, 2).number(format.bitsPerSample, 2);
    }

    std::vector<std::byte> content;
};

} // namespace valtor::tests
