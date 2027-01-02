#include "standalone/practice/TrackDecoder.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TrackFiles.h"
#include "tests/support/WavBuilder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <random>

using Catch::Matchers::WithinAbs;
using namespace valtor::tests;
using valtor::standalone::BackingTrack;
using valtor::standalone::TrackDecoder;
using valtor::standalone::TrackProblem;

namespace {

void decodeAll(TrackDecoder& decoder, BackingTrack& track) {
    int pieces = 0;
    while (decoder.decodeNext(track)) {
        REQUIRE(++pieces < 10000);
    }
    CHECK(track.isFinished());
}

/// Counts how often the left channel rises through zero.
int risesIn(const BackingTrack& track, std::int64_t start, std::int64_t end) {
    int rises = 0;
    for (std::int64_t i = start + 1; i < end; ++i) {
        rises += track.frame(i - 1)[0] < 0.0F && track.frame(i)[0] >= 0.0F ? 1 : 0;
    }
    return rises;
}

void keepBeginning(const juce::File& file, double share) {
    juce::MemoryBlock content;
    REQUIRE(file.loadFileAsData(content));
    const auto size = static_cast<std::size_t>(share * static_cast<double>(content.getSize()));
    REQUIRE(file.replaceWithData(content.getData(), size));
}

} // namespace

TEST_CASE("TrackDecoder reads WAV, FLAC and OGG files", "[app][backing]") {
    const juce::String name = GENERATE("a.wav", "a.flac", "a.ogg");
    const TemporaryFolder folder;
    const auto file = toFile(folder.path()).getChildFile(name);
    const auto left = trackTone(440.0, 44100.0, 1.0);
    const auto right = trackTone(880.0, 44100.0, 1.0);
    writeTrack(file, 44100.0, left, right, name.endsWith("ogg") ? 32 : 24);

    TrackDecoder decoder;
    REQUIRE(decoder.open(file) == TrackProblem::none);
    BackingTrack track{decoder.sampleRate(), decoder.expectedLength()};
    decodeAll(decoder, track);

    CAPTURE(name);
    CHECK(decoder.problem() == TrackProblem::none);
    CHECK(track.sampleRate() == 44100);
    REQUIRE(track.length() == 44100);
    // OGG leaves out what is hard to hear.
    const float tolerance = name.endsWith("ogg") ? 0.05F : 0.0001F;
    for (const int i : {1000, 20000, 40000}) {
        const auto index = static_cast<std::size_t>(i);
        CHECK_THAT(track.frame(i)[0], WithinAbs(left[index], tolerance));
        CHECK_THAT(track.frame(i)[1], WithinAbs(right[index], tolerance));
    }
}

TEST_CASE("TrackDecoder reads mono MP3 files to both sides", "[app][backing]") {
    const TemporaryFolder folder;
    const auto file = toFile(folder.path()).getChildFile("a.mp3");
    writeMp3Tone(file);

    TrackDecoder decoder;
    REQUIRE(decoder.open(file) == TrackProblem::none);
    BackingTrack track{decoder.sampleRate(), decoder.expectedLength()};
    decodeAll(decoder, track);

    CHECK(decoder.problem() == TrackProblem::none);
    CHECK(track.sampleRate() == 44100);
    // The encoder adds up to three frames of silence.
    CHECK_THAT(static_cast<double>(track.length()), WithinAbs(0.4 * 44100.0, 3.0 * 1152.0));
    CHECK_THAT(static_cast<double>(risesIn(track, 4410, 13230)), WithinAbs(0.2 * 440.0, 1.0));
    CHECK(std::abs(track.frame(8000)[0]) <= 0.7F);
    CHECK(track.frame(8000)[0] == track.frame(8000)[1]);
}

TEST_CASE("TrackDecoder rejects files that are no sound", "[app][backing]") {
    const juce::String name = GENERATE("a.wav", "a.flac", "a.ogg", "a.mp3", "a.txt");
    const auto size = GENERATE(0U, 10U, 5000U);
    const TemporaryFolder folder;
    const auto file = toFile(folder.path()).getChildFile(name);
    std::mt19937 random{7};
    juce::MemoryBlock noise{size};
    for (auto& byte : noise) {
        byte = static_cast<char>(random() & 0xFFU);
    }
    REQUIRE(file.replaceWithData(noise.getData(), noise.getSize()));

    TrackDecoder decoder;
    auto problem = decoder.open(file);
    if (problem == TrackProblem::none) {
        BackingTrack track{decoder.sampleRate(), decoder.expectedLength()};
        decodeAll(decoder, track);
        problem = decoder.problem();
    }

    CAPTURE(name, size);
    CHECK(problem != TrackProblem::none);
    CHECK(decoder.open(file.getSiblingFile("none.wav")) == TrackProblem::missing);
}

TEST_CASE("TrackDecoder survives files that were cut off", "[app][backing]") {
    const juce::String name = GENERATE("a.wav", "a.flac", "a.ogg", "a.mp3");
    const double share = GENERATE(0.01, 0.1, 0.5, 0.9);
    const TemporaryFolder folder;
    const auto file = toFile(folder.path()).getChildFile(name);
    if (name.endsWith("mp3")) {
        writeMp3Tone(file);
    } else {
        const auto tone = trackTone(440.0, 44100.0, 1.0);
        writeTrack(file, 44100.0, tone, tone, name.endsWith("ogg") ? 32 : 24);
    }
    keepBeginning(file, share);

    TrackDecoder decoder;
    const auto problem = decoder.open(file);
    std::int64_t length = 0;
    if (problem == TrackProblem::none) {
        BackingTrack track{decoder.sampleRate(), decoder.expectedLength()};
        decodeAll(decoder, track);
        length = track.length();
    }

    CAPTURE(name, share, static_cast<int>(problem), static_cast<int>(decoder.problem()));
    CHECK(length <= 44100);
}

TEST_CASE("TrackDecoder rejects impossible sample rates", "[app][backing]") {
    const auto rate = GENERATE(0U, 1U, 4000000U);
    const TemporaryFolder folder;
    const std::vector<float> samples(1000, 0.1F);
    WavBuilder{}.format({.sampleRate = rate}).floatData(samples).writeTo(folder.path() / "a.wav");

    TrackDecoder decoder;
    const auto problem = decoder.open(toFile(folder.path()).getChildFile("a.wav"));

    CHECK(problem == TrackProblem::unreadable);
}
