#include "standalone/practice/BackingTrackPlayer.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TrackFiles.h"
#include "tests/support/TrackListening.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

using Catch::Matchers::WithinAbs;
using namespace valtor::tests;
using valtor::standalone::BackingTrackPlayer;
using valtor::standalone::TrackTuning;

namespace {

constexpr double toneFrequency = 443.0;
constexpr double beatSeconds = 0.5;
/// Far below what can be heard as a wrong time next to a guitar.
constexpr double allowedError = 0.003;

/// Soft, short tones at every beat but the first.
std::vector<float> beats(double sampleRate, double seconds) {
    std::vector<float> samples(static_cast<std::size_t>(seconds * sampleRate));
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double time = static_cast<double>(i) / sampleRate;
        const double beat = std::max(1.0, std::round(time / beatSeconds));
        const double distance = time - beat * beatSeconds;
        const double envelope = std::exp(-0.5 * std::pow(distance / 0.01, 2.0));
        const double angle = 2.0 * std::numbers::pi * 600.0 * distance;
        samples[i] = static_cast<float>(0.5 * envelope * std::sin(angle));
    }
    return samples;
}

struct Fixture {
    explicit Fixture(const std::vector<float>& track, double fileRate = deviceRate) {
        const auto file = toFile(folder.path()).getChildFile("track.wav");
        writeTrack(file, fileRate, track, track);
        player.prepare(deviceRate, blockSize);
        player.setVolume(0.0F);
        player.open(file);
        waitForFile(player);
    }

    /// Lets the player get ready while it is paused, then plays.
    std::vector<float> playFrom(double position, double seconds) {
        player.seek(position);
        listen(player, 0.1);
        player.setPlaying(true);
        return listen(player, seconds);
    }

    TemporaryFolder folder;
    BackingTrackPlayer player;
};

/// The middle of the beat that is heard around this moment.
double beatNear(const std::vector<float>& heard, double seconds) {
    const auto first = static_cast<std::size_t>((seconds - 0.1) * deviceRate);
    const auto last = static_cast<std::size_t>((seconds + 0.1) * deviceRate);
    REQUIRE(last < heard.size());
    double sum = 1e-20;
    double weighted = 0.0;
    for (std::size_t i = first; i < last; ++i) {
        const double energy = static_cast<double>(heard[i]) * heard[i];
        sum += energy;
        weighted += energy * static_cast<double>(i);
    }
    CHECK(sum > 1.0); // There is a beat.
    return weighted / sum / deviceRate;
}

/// The rising passages through zero per second, without the first tenth.
double frequencyOf(const std::vector<float>& heard) {
    const auto first = static_cast<std::size_t>(0.1 * deviceRate);
    int crossings = 0;
    for (std::size_t i = first + 1; i < heard.size(); ++i) {
        crossings += heard[i - 1] < 0.0F && heard[i] >= 0.0F ? 1 : 0;
    }
    return crossings * deviceRate / static_cast<double>(heard.size() - first);
}

} // namespace

TEST_CASE("Backing tracks change speed and pitch independently", "[app][backing]") {
    const double fileRate = GENERATE(44100.0, 48000.0);
    const auto tuning = GENERATE(
        TrackTuning{.speedPercent = 50, .semitones = 0},
        TrackTuning{.speedPercent = 150, .semitones = 0},
        TrackTuning{.speedPercent = 100, .semitones = 12},
        TrackTuning{.speedPercent = 70, .semitones = -12}
    );
    Fixture fixture{trackTone(toneFrequency, fileRate, 3.0), fileRate};
    CAPTURE(fileRate, tuning.speedPercent, tuning.semitones);

    fixture.player.setTuning(tuning);
    const auto heard = fixture.playFrom(0.5, 1.1);

    const double expected = toneFrequency * std::exp2(tuning.semitones / 12.0);
    CHECK_THAT(frequencyOf(heard), WithinAbs(expected, 3.0));
    CHECK_THAT(loudest(heard), WithinAbs(0.5, 0.1));
    CHECK_THAT(
        fixture.player.state().positionSeconds,
        WithinAbs(0.5 + 1.1 * tuning.speedPercent / 100.0, allowedError + blockSize / deviceRate)
    );
}

TEST_CASE("At normal speed and pitch a backing track is not changed at all", "[app][backing]") {
    const auto tone = trackTone(toneFrequency, deviceRate, 3.0);
    Fixture untouched{tone};
    Fixture fixture{tone};
    fixture.player.setTuning({.speedPercent = 80, .semitones = 3});
    fixture.playFrom(0.0, 0.3);
    fixture.player.setPlaying(false);
    fixture.player.setTuning({});

    untouched.playFrom(0.0, 0.3); // Lets the volume settle there as well.
    untouched.player.setPlaying(false);
    // The pause itself takes a moment.
    listen(untouched.player, 0.1);
    listen(fixture.player, 0.1);
    const bool isSame = fixture.playFrom(1.0, 0.5) == untouched.playFrom(1.0, 0.5);
    CHECK(isSame);

    // The same without a pause.
    fixture.player.setTuning({.speedPercent = 80, .semitones = 0});
    listen(fixture.player, 0.2);
    fixture.player.setTuning({});
    listen(fixture.player, 0.2);
    const auto next = static_cast<std::ptrdiff_t>(
        std::llround(fixture.player.state().positionSeconds * deviceRate)
    );
    const auto heard = listen(fixture.player, 0.1);
    // The player reads a few samples ahead. How many doesn't matter here.
    constexpr std::ptrdiff_t mostAhead = 100;
    const auto isHeardAt = [&](std::ptrdiff_t position) {
        // The file has 24 bits.
        return std::ranges::equal(
            heard,
            std::span{tone}.subspan(static_cast<std::size_t>(position), heard.size()),
            [](float first, float second) { return std::abs(first - second) < 1e-6F; }
        );
    };
    bool isUnchanged = false;
    for (std::ptrdiff_t ahead = 0; ahead < mostAhead; ++ahead) {
        isUnchanged = isUnchanged || isHeardAt(next - ahead);
    }
    CHECK(isUnchanged);
}

TEST_CASE("A slower backing track starts in time and shows what is heard", "[app][backing]") {
    const int speedPercent = GENERATE(50, 83, 125);
    CAPTURE(speedPercent);
    const double speed = speedPercent / 100.0;
    Fixture fixture{beats(44100.0, 10.0), 44100.0};
    fixture.player.setTuning({.speedPercent = speedPercent, .semitones = 2});

    const auto heard = fixture.playFrom(1.2, 0.3 / speed + 0.15);

    const double beat = beatNear(heard, 0.3 / speed);
    CHECK_THAT(beat, WithinAbs(0.3 / speed, allowedError));
    const double shown = fixture.player.state().positionSeconds;
    const double atBeat = shown - speed * (static_cast<double>(heard.size()) / deviceRate - beat);
    CHECK_THAT(atBeat, WithinAbs(1.5, allowedError));
}

TEST_CASE("Jumps and changes of speed stay in time while a track plays", "[app][backing]") {
    Fixture fixture{beats(deviceRate, 20.0)};
    auto& player = fixture.player;
    fixture.playFrom(1.0, 0.3);

    // Each change is followed by a beat, which must come when the shown position says.
    const auto errorAtBeat = [&](double beatPosition, double speed) {
        const double before = player.state().positionSeconds;
        const double wait = (beatPosition - before) / speed;
        REQUIRE(wait > 0.1);
        return std::abs(beatNear(listen(player, wait + 0.15), wait) - wait);
    };
    player.setTuning({.speedPercent = 80, .semitones = 0});
    listen(player, 0.05);
    CHECK(errorAtBeat(2.0, 0.8) < allowedError);
    player.setTuning({.speedPercent = 60, .semitones = -3});
    listen(player, 0.3); // The change itself is spread over a tenth of a second.
    CHECK(errorAtBeat(3.0, 0.6) < allowedError);
    player.seek(10.2);
    listen(player, 0.05);
    CHECK_THAT(player.state().positionSeconds, WithinAbs(10.2, 0.02));
    CHECK(errorAtBeat(10.5, 0.6) < allowedError);
    player.setTuning({});
    listen(player, 0.05);
    CHECK(errorAtBeat(11.0, 1.0) < allowedError);
}

TEST_CASE("A slower loop repeats without drift over many rounds", "[app][backing]") {
    constexpr int numRounds = 40;
    constexpr double roundSeconds = 1.0 / 0.7;
    Fixture fixture{beats(44100.0, 4.0), 44100.0};
    fixture.player.setLoopStart(0.75);
    fixture.player.setLoopEnd(1.75);
    fixture.player.setLooping(true);
    fixture.player.setTuning({.speedPercent = 70, .semitones = 0});

    const auto heard = fixture.playFrom(0.75, (numRounds + 1) * roundSeconds);

    for (const int round : {0, 1, 2, numRounds}) {
        CAPTURE(round);
        const double expected = round * roundSeconds + 0.25 / 0.7;
        CHECK_THAT(beatNear(heard, expected), WithinAbs(expected, allowedError));
    }
}

TEST_CASE("A slower loop has no gap where it repeats", "[app][backing]") {
    Fixture fixture{trackTone(440.0, deviceRate, 3.0)};
    fixture.player.setLoopStart(0.5);
    fixture.player.setLoopEnd(1.0); // A whole number of periods.
    fixture.player.setLooping(true);
    fixture.player.setTuning({.speedPercent = 80, .semitones = 0});

    const auto heard = fixture.playFrom(0.5, 3.0);

    constexpr std::size_t windowLength = 480;
    float quietest = 1.0F;
    for (std::size_t i = windowLength; i + windowLength < heard.size(); i += windowLength) {
        const auto first = heard.begin() + static_cast<std::ptrdiff_t>(i);
        quietest = std::min(quietest, loudest({first, first + windowLength}));
    }
    CHECK(quietest > 0.45F);
}

TEST_CASE("Changing speed and pitch while playing doesn't click", "[app][backing]") {
    Fixture fixture{trackTone(toneFrequency, 44100.0, 12.0), 44100.0};
    auto& player = fixture.player;
    auto heard = fixture.playFrom(0.0, 0.2);
    const auto change = [&](TrackTuning tuning) {
        player.setTuning(tuning);
        const auto more = listen(player, 0.25);
        heard.insert(heard.end(), more.begin(), more.end());
    };

    for (int speed = 100; speed >= 50; speed -= 10) {
        change({.speedPercent = speed, .semitones = 0});
    }
    change({.speedPercent = 150, .semitones = 0});
    change({.speedPercent = 150, .semitones = -7});
    player.seek(5.0);
    change({.speedPercent = 100, .semitones = -7});
    player.setLoopEnd(5.1); // Has been read already.
    player.setLoopStart(4.9);
    player.setLooping(true);
    change({.speedPercent = 90, .semitones = -1});
    player.setPlaying(false);
    change({.speedPercent = 80, .semitones = -1});
    player.setPlaying(true);
    change({.speedPercent = 80, .semitones = -1});
    change({});

    // The tone itself has steps of 0.029. A click would have some of up to 1.
    CHECK(steepestStep(heard) < 0.04F);
    CHECK(loudest(heard) < 0.7F);
}

TEST_CASE("A jump just before a pause isn't lost", "[app][backing]") {
    Fixture fixture{trackTone(toneFrequency, deviceRate, 5.0)};
    fixture.player.setTuning({.speedPercent = 80, .semitones = 0});
    fixture.playFrom(1.0, 0.2);

    fixture.player.seek(3.0);
    listen(fixture.player, 0.005); // The new place isn't ready yet.
    fixture.player.setPlaying(false);
    listen(fixture.player, 0.1);

    CHECK_THAT(fixture.player.state().positionSeconds, WithinAbs(3.0, 0.01));
}

TEST_CASE("A slower backing track plays to its end and starts over", "[app][backing]") {
    Fixture fixture{beats(deviceRate, 1.1)};
    fixture.player.setTuning({.speedPercent = 50, .semitones = 0});

    const auto heard = fixture.playFrom(0.0, 2.6);

    CHECK_THAT(beatNear(heard, 2.0), WithinAbs(2.0, allowedError));
    CHECK_FALSE(fixture.player.isPlaying());
    CHECK(fixture.player.state().positionSeconds == 0.0);
}

TEST_CASE("Speed and pitch are kept within their limits", "[app][backing]") {
    BackingTrackPlayer player;

    player.setTuning({.speedPercent = 7, .semitones = 100});
    CHECK(player.state().tuning == TrackTuning{.speedPercent = 50, .semitones = 12});
    player.restore({.tuning = {.speedPercent = 1000, .semitones = -100}});
    CHECK(player.state().tuning == TrackTuning{.speedPercent = 150, .semitones = -12});
}

TEST_CASE("Changing speed and pitch never allocates on the audio thread", "[app][backing]") {
    Fixture fixture{trackTone(toneFrequency, 44100.0, 5.0), 44100.0};
    std::array<float, blockSize> samples{};
    const std::array<float*, 2> channels{samples.data(), samples.data()};
    int allocations = 0;
    const auto play = [&](TrackTuning tuning) {
        fixture.player.setTuning(tuning);
        const AllocationGuard guard;
        for (int i = 0; i < 60; ++i) {
            fixture.player.afterRig(valtor::engine::AudioBlock{channels.data(), 2, blockSize});
        }
        allocations += guard.allocationCount();
    };

    play({.speedPercent = 80, .semitones = 0});
    fixture.player.setPlaying(true);
    play({.speedPercent = 50, .semitones = 5});
    fixture.player.seek(2.0);
    play({.speedPercent = 150, .semitones = -12});
    play({});

    CHECK(allocations == 0);
}
