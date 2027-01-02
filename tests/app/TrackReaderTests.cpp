#include "standalone/practice/TrackReader.h"
#include "tests/support/TrackFiles.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using valtor::standalone::BackingTrack;
using valtor::standalone::TrackReader;
using valtor::tests::trackTone;

namespace {

constexpr int sampleRate = 48000;
constexpr double toneFrequency = 443.0; // Never repeats exactly within the loops below.

/// The largest step between two samples of the tone. A fade adds a little.
constexpr float largestStep = 0.029F + 0.005F;

void fill(BackingTrack& track, const std::vector<float>& samples) {
    REQUIRE(track.append(samples, samples));
    track.finish();
}

std::vector<float> read(TrackReader& reader, int numSamples) {
    std::vector<float> result(static_cast<std::size_t>(numSamples));
    for (float& sample : result) {
        sample = reader.next()[0];
    }
    return result;
}

float steepestStep(const std::vector<float>& samples) {
    float result = 0.0F;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        result = std::max(result, std::abs(samples[i] - samples[i - 1]));
    }
    return result;
}

} // namespace

TEST_CASE("BackingTrack turns unusable samples into silence", "[app][backing]") {
    BackingTrack track{sampleRate, 3};
    const float infinity = std::numeric_limits<float>::infinity();
    const float notANumber = std::numeric_limits<float>::quiet_NaN();

    fill(track, {0.5F, infinity, notANumber});

    CHECK(track.frame(0)[0] == 0.5F);
    CHECK(track.frame(1)[0] == 0.0F);
    CHECK(track.frame(2)[1] == 0.0F);
    CHECK(track.frame(3)[0] == 0.0F);
    CHECK(track.frame(-1)[0] == 0.0F);
}

TEST_CASE("A repeated section keeps its exact length and doesn't click", "[app][backing]") {
    BackingTrack track{sampleRate, sampleRate};
    fill(track, trackTone(toneFrequency, sampleRate, 1.0));
    TrackReader reader{track};
    constexpr int start = 10000;
    constexpr int length = 7001;
    reader.setLoop({.start = start, .end = start + length});

    const auto heard = read(reader, start + 3 * length);

    CHECK(steepestStep(heard) < largestStep);
    // Right from its first sample, the section sounds as if nothing was faded.
    for (const int i : {0, 1, 500, 5000}) {
        const float expected = track.frame(start + i)[0];
        CHECK(heard[static_cast<std::size_t>(start + length + i)] == expected);
        CHECK(heard[static_cast<std::size_t>(start + 2 * length + i)] == expected);
    }
}

TEST_CASE("A whole track repeats without a click at its hard edges", "[app][backing]") {
    BackingTrack track{sampleRate, 12000};
    fill(track, std::vector<float>(12000, 0.5F));
    TrackReader reader{track};
    reader.setLoop({.start = 0, .end = 12000});

    const auto heard = read(reader, 36000);

    CHECK(steepestStep(heard) < 0.011F);
    CHECK(reader.position() == 0);
}

TEST_CASE("Play past the end of a new loop jumps to its start", "[app][backing]") {
    BackingTrack track{sampleRate, sampleRate};
    fill(track, trackTone(toneFrequency, sampleRate, 1.0));
    TrackReader reader{track};
    reader.restartAt(30000);
    auto heard = read(reader, 100);

    reader.setLoop({.start = 5000, .end = 15000});
    const auto after = read(reader, 1000);

    CHECK(reader.position() == 6000);
    heard.insert(heard.end(), after.begin(), after.end());
    CHECK(steepestStep(std::vector<float>(heard.begin() + 1, heard.end())) < largestStep);
}

TEST_CASE("Sections too short to fade are not repeated", "[app][backing]") {
    BackingTrack track{sampleRate, sampleRate};
    fill(track, trackTone(toneFrequency, sampleRate, 1.0));
    TrackReader reader{track};
    reader.setLoop({.start = 100, .end = 100 + reader.minimumLoop() - 1});

    read(reader, 20000);

    CHECK(reader.position() == 20000);
}
