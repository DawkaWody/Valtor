#include "engine/cab/WavReader.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/WavBuilder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <array>
#include <limits>
#include <random>

using valtor::engine::decodeWav;
using valtor::engine::maximumWavBytes;
using valtor::engine::readWavFile;
using valtor::tests::TemporaryFolder;
using valtor::tests::WavBuilder;

namespace {

constexpr std::array floatSamples{0.5F, -0.25F, 1.0F, -1.0F};

WavBuilder validFloatFile() {
    return WavBuilder{}.format({}).floatData(floatSamples);
}

} // namespace

TEST_CASE("WavReader reads whole numbers of every size", "[engine][cab]") {
    const std::uint32_t bits = GENERATE(16U, 24U, 32U);
    const bool isExtensible = GENERATE(false, true);
    CAPTURE(bits, isExtensible);
    const WavBuilder::Format format{
        .encoding = WavBuilder::integerEncoding, .sampleRate = 44100, .bitsPerSample = bits
    };
    const auto numBytes = static_cast<int>(bits / 8);
    const std::uint32_t half = 1U << (bits - 2);
    WavBuilder file;
    isExtensible ? file.extensibleFormat(format) : file.format(format);
    file.chunkHeader("data", 3 * static_cast<std::size_t>(numBytes));
    file.number(half, numBytes).number(0U - half, numBytes).number(1U << (bits - 1), numBytes);

    const auto audio = decodeWav(file.bytes());

    REQUIRE(audio);
    CHECK(audio->sampleRate == 44100.0);
    CHECK(audio->channels == std::vector<std::vector<float>>{{0.5F, -0.5F, -1.0F}});
}

TEST_CASE("WavReader reads decimal samples", "[engine][cab]") {
    const bool isExtensible = GENERATE(false, true);
    WavBuilder file;
    isExtensible ? file.extensibleFormat({}) : file.format({});
    file.floatData(floatSamples);

    const auto audio = decodeWav(file.bytes());

    REQUIRE(audio);
    REQUIRE(audio->channels.size() == 1);
    CHECK(std::ranges::equal(audio->channels[0], floatSamples));
}

TEST_CASE("WavReader separates stereo channels", "[engine][cab]") {
    const auto file = WavBuilder{}.format({.numChannels = 2}).floatData(floatSamples);

    const auto audio = decodeWav(file.bytes());

    REQUIRE(audio);
    CHECK(audio->channels == std::vector<std::vector<float>>{{0.5F, 1.0F}, {-0.25F, -1.0F}});
}

TEST_CASE("WavReader skips chunks it does not know", "[engine][cab]") {
    WavBuilder file;
    // An odd size is followed by one filler byte.
    file.chunkHeader("LIST", 3).text("abc").number(0, 1).format({});
    file.chunkHeader("fact", 4).number(4, 4).floatData(floatSamples);
    file.chunkHeader("junk", 0);

    const auto audio = decodeWav(file.bytes());

    REQUIRE(audio);
    CHECK(audio->channels[0].size() == floatSamples.size());
}

TEST_CASE("WavReader rejects a file cut off at any point", "[engine][cab]") {
    const auto file = validFloatFile();
    const std::span<const std::byte> bytes{file.bytes()};
    bool wasAnyAccepted = false;

    for (std::size_t length = 0; length < bytes.size(); ++length) {
        // A copy of the exact size lets the memory checks notice reading too far.
        const std::vector<std::byte> cut{bytes.begin(), bytes.begin() + static_cast<long>(length)};
        wasAnyAccepted = wasAnyAccepted || decodeWav(cut).has_value();
    }

    CHECK_FALSE(wasAnyAccepted);
    CHECK(decodeWav(bytes).has_value());
}

TEST_CASE("WavReader rejects absurd formats", "[engine][cab]") {
    using Format = WavBuilder::Format;
    const auto format = GENERATE(
        Format{.encoding = 2},
        Format{.encoding = 6, .bitsPerSample = 8},
        Format{.numChannels = 0},
        Format{.numChannels = 3},
        Format{.numChannels = 65535},
        Format{.sampleRate = 0},
        Format{.sampleRate = 7999},
        Format{.sampleRate = 4294967295U},
        Format{.bitsPerSample = 0},
        Format{.bitsPerSample = 64},
        Format{.encoding = 1, .bitsPerSample = 8},
        Format{.encoding = 1, .bitsPerSample = 65535}
    );
    CAPTURE(format.encoding, format.numChannels, format.sampleRate, format.bitsPerSample);
    const auto plain = WavBuilder{}.format(format).floatData(floatSamples);
    const auto extensible = WavBuilder{}.extensibleFormat(format).floatData(floatSamples);

    CHECK_FALSE(decodeWav(plain.bytes()));
    CHECK_FALSE(decodeWav(extensible.bytes()));
}

TEST_CASE("WavReader rejects damaged structure", "[engine][cab]") {
    SECTION("sound larger than the file") {
        const auto claimedSize = GENERATE(17U, 0x7FFFFFFFU, 0xFFFFFFFFU);
        auto file = WavBuilder{}.format({}).chunkHeader("data", claimedSize);
        file.number(0, 4).number(0, 4).number(0, 4).number(0, 4);
        CHECK_FALSE(decodeWav(file.bytes()));
    }
    SECTION("unknown chunk larger than the file") {
        const auto file = WavBuilder{}.format({}).chunkHeader("LIST", 0xFFFFFFFFU);
        CHECK_FALSE(decodeWav(file.bytes()));
    }
    SECTION("sound before its format") {
        const auto file = WavBuilder{}.floatData(floatSamples).format({});
        CHECK_FALSE(decodeWav(file.bytes()));
    }
    SECTION("no sound") {
        CHECK_FALSE(decodeWav(WavBuilder{}.format({}).bytes()));
        CHECK_FALSE(decodeWav(WavBuilder{}.format({}).floatData({}).bytes()));
    }
    SECTION("format chunk too short") {
        auto file = WavBuilder{}.chunkHeader("fmt ", 4).number(3, 2).number(1, 2);
        CHECK_FALSE(decodeWav(file.floatData(floatSamples).bytes()));
    }
    SECTION("another kind of file") {
        const auto file = WavBuilder{};
        auto bytes = file.bytes();
        bytes[0] = std::byte{'X'};
        CHECK_FALSE(decodeWav(bytes));
    }
}

TEST_CASE("WavReader rejects samples that are not numbers", "[engine][cab]") {
    const float bad = GENERATE(
        std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity()
    );
    const std::array samples{0.5F, bad};

    CHECK_FALSE(decodeWav(WavBuilder{}.format({}).floatData(samples).bytes()));
}

TEST_CASE("WavReader survives random damage", "[engine][cab]") {
    std::mt19937 random{1234};
    const auto original = validFloatFile().bytes();
    std::uniform_int_distribution<std::size_t> position{0, original.size() - 1};
    std::uniform_int_distribution<int> value{0, 255};

    for (int attempt = 0; attempt < 5000; ++attempt) {
        auto damaged = original;
        for (int i = 0; i < 4; ++i) {
            damaged[position(random)] = static_cast<std::byte>(value(random));
        }
        const auto audio = decodeWav(damaged);
        if (audio) {
            REQUIRE(audio->channels.front().size() <= original.size());
        }
    }
}

TEST_CASE("WavReader reads files and refuses unsuitable ones", "[engine][cab]") {
    const TemporaryFolder folder;
    const auto good = folder.path() / "good.wav";
    validFloatFile().writeTo(good);
    const auto empty = folder.path() / "empty.wav";
    std::ofstream{empty}.close();
    const auto huge = folder.path() / "huge.wav";
    validFloatFile().writeTo(huge);
    std::filesystem::resize_file(huge, maximumWavBytes + 1);

    CHECK(readWavFile(good));
    CHECK_FALSE(readWavFile(empty));
    CHECK_FALSE(readWavFile(huge));
    CHECK_FALSE(readWavFile(folder.path()));
    CHECK_FALSE(readWavFile(folder.path() / "missing.wav"));
}
