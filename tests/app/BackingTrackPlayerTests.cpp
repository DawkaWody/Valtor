#include "standalone/practice/BackingTrackPlayer.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TrackFiles.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <thread>
#include <vector>

using Catch::Matchers::WithinAbs;
using namespace valtor::tests;
using valtor::engine::AudioBlock;
using valtor::standalone::BackingTrackPlayer;
using valtor::standalone::BackingTrackState;
using valtor::standalone::TrackProblem;

namespace {

constexpr double deviceRate = 48000.0;
constexpr int blockSize = 128;
constexpr double toneFrequency = 443.0;
/// Fades are over after this many samples.
constexpr std::size_t settled = 1000;

/// Waits until files are read. Fails instead of waiting forever.
BackingTrackPlayer::Status waitForFile(BackingTrackPlayer& player) {
    auto status = player.status();
    for (int i = 0; i < 10000; ++i) {
        if (status.opening == juce::File{} && status.loadedShare >= 1.0) {
            return status;
        }
        juce::Thread::sleep(1);
        status = player.status();
    }
    throw std::runtime_error{"The file was never read"};
}

/// What the player adds to a silent rig, on the left side.
std::vector<float> listen(BackingTrackPlayer& player, double seconds) {
    const int numBlocks = static_cast<int>(seconds * deviceRate / blockSize);
    std::vector<float> heard;
    std::array<float, blockSize> left{};
    std::array<float, blockSize> right{};
    const std::array<float*, 2> channels{left.data(), right.data()};
    for (int i = 0; i < numBlocks; ++i) {
        left.fill(0.0F);
        right.fill(0.0F);
        player.afterRig(AudioBlock{channels.data(), 2, blockSize});
        heard.insert(heard.end(), left.begin(), left.end());
    }
    return heard;
}

float steepestStep(const std::vector<float>& samples) {
    float result = 0.0F;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        result = std::max(result, std::abs(samples[i] - samples[i - 1]));
    }
    return result;
}

float loudest(const std::vector<float>& samples) {
    float result = 0.0F;
    for (const float sample : samples) {
        result = std::max(result, std::abs(sample));
    }
    return result;
}

/// Half as steep as the steepest step a click would make, and more than a fade makes.
constexpr float largestStep = 0.029F + 0.006F;

/// A player with a long tone at full volume.
struct Fixture {
    explicit Fixture(double fileRate = deviceRate, double seconds = 2.0)
        : file(toFile(folder.path()).getChildFile("tone.wav")) {
        const auto tone = trackTone(toneFrequency, fileRate, seconds);
        writeTrack(file, fileRate, tone, tone);
        player.prepare(deviceRate, blockSize);
        player.setVolume(0.0F);
        player.open(file);
        waitForFile(player);
    }

    TemporaryFolder folder;
    juce::File file;
    BackingTrackPlayer player;
};

} // namespace

TEST_CASE("Backing tracks keep pitch and speed at any sample rate", "[app][backing]") {
    const double fileRate = GENERATE(22050.0, 44100.0, 48000.0, 96000.0);
    Fixture fixture{fileRate};

    fixture.player.setPlaying(true);
    const auto heard = listen(fixture.player, 1.0);

    const auto expected = trackTone(toneFrequency, deviceRate, 1.0);
    float largestError = 0.0F;
    for (std::size_t i = settled; i < heard.size(); ++i) {
        largestError = std::max(largestError, std::abs(heard[i] - expected[i]));
    }
    CAPTURE(fileRate);
    CHECK(largestError < 0.001F);
    CHECK_THAT(fixture.player.state().positionSeconds, WithinAbs(1.0, 0.01));
}

TEST_CASE("The backing track is added to the rig at its own volume", "[app][backing]") {
    Fixture fixture;
    fixture.player.setPlaying(true);
    listen(fixture.player, 0.1);
    fixture.player.setVolume(-20.0F);
    listen(fixture.player, 0.1);
    std::vector<float> output(blockSize, 1.0F);
    const std::array<float*, 1> mono{output.data()};

    const float quiet = loudest(listen(fixture.player, 0.1));
    fixture.player.afterRig(AudioBlock{mono.data(), 1, blockSize});

    CHECK_THAT(quiet, WithinAbs(0.05F, 0.001F));
    for (const float sample : output) {
        CHECK_THAT(sample, WithinAbs(1.0F, 0.051F));
    }
}

TEST_CASE("Pausing, continuing, jumping and looping don't click", "[app][backing]") {
    Fixture fixture{44100.0};
    auto& player = fixture.player;
    std::vector<float> heard;
    const auto keepListening = [&] {
        const auto more = listen(player, 0.3);
        heard.insert(heard.end(), more.begin(), more.end());
    };

    player.setPlaying(true);
    keepListening();
    player.setPlaying(false);
    keepListening();
    const double pausedAt = player.state().positionSeconds;
    keepListening();
    CHECK(player.state().positionSeconds == pausedAt);
    player.setPlaying(true);
    keepListening();
    player.seek(1.2);
    keepListening();
    player.setLoopStart(0.4);
    player.setLoopEnd(0.5);
    player.setLooping(true);
    keepListening();
    const double inLoop = player.state().positionSeconds;
    player.setLooping(false);
    keepListening();

    CHECK(inLoop >= 0.39);
    CHECK(inLoop <= 0.5);
    CHECK(player.state().positionSeconds > 0.6);
    CHECK(steepestStep(heard) < largestStep);
}

TEST_CASE("A backing track stops at its end and starts over", "[app][backing]") {
    Fixture fixture{44100.0, 0.5};
    fixture.player.setPlaying(true);

    const auto heard = listen(fixture.player, 0.6);

    CHECK_FALSE(fixture.player.isPlaying());
    CHECK(fixture.player.state().positionSeconds == 0.0);
    CHECK(steepestStep(heard) < largestStep);
    CHECK(loudest(listen(fixture.player, 0.1)) == 0.0F);
    fixture.player.setPlaying(true);
    CHECK(loudest(listen(fixture.player, 0.1)) > 0.4F);
}

TEST_CASE("The audio thread of the backing track never allocates", "[app][backing]") {
    Fixture fixture{44100.0};
    auto& player = fixture.player;
    std::array<float, blockSize> samples{};
    const std::array<float*, 2> channels{samples.data(), samples.data()};
    const AudioBlock block{channels.data(), 2, blockSize};
    int allocations = 0;
    const auto play = [&] {
        const AllocationGuard guard;
        for (int i = 0; i < 100; ++i) {
            player.afterRig(block);
        }
        allocations += guard.allocationCount();
    };

    player.setPlaying(true);
    play();
    player.seek(1.0);
    player.setLoopEnd(0.3);
    player.setLooping(true);
    play();
    player.open(fixture.file);
    waitForFile(player);
    play();
    player.setPlaying(true);
    play();

    CHECK(allocations == 0);
    CHECK(player.state().positionSeconds > 0.0);
}

TEST_CASE("A damaged file leaves the current backing track in place", "[app][backing]") {
    Fixture fixture;
    const auto damaged = fixture.file.getSiblingFile("damaged.flac");
    REQUIRE(damaged.replaceWithText("This is no sound."));

    fixture.player.open(damaged);
    const auto status = waitForFile(fixture.player);
    fixture.player.setPlaying(true);
    const auto heard = listen(fixture.player, 0.2);

    CHECK(status.problem == TrackProblem::unreadable);
    CHECK(status.problemFile == damaged);
    CHECK(status.file == fixture.file);
    CHECK(fixture.player.state().file == fixture.file);
    CHECK(loudest(heard) > 0.4F);
}

TEST_CASE("A new backing track starts at its beginning without a loop", "[app][backing]") {
    Fixture fixture;
    fixture.player.setLoopStart(0.5);
    fixture.player.setLoopEnd(1.0);
    fixture.player.setLooping(true);
    fixture.player.setPlaying(true);
    listen(fixture.player, 0.2);
    const auto other = fixture.file.getSiblingFile("other.wav");
    REQUIRE(fixture.file.copyFileTo(other));

    fixture.player.open(other);
    waitForFile(fixture.player);
    listen(fixture.player, 0.1);

    const auto state = fixture.player.state();
    CHECK_FALSE(fixture.player.isPlaying());
    CHECK(state.file == other);
    CHECK(state.positionSeconds == 0.0);
    CHECK_FALSE(state.isLooping);
    CHECK(state.volumeDb == 0.0F);
}

TEST_CASE("Moving one end of a loop past the other keeps it usable", "[app][backing]") {
    Fixture fixture;
    auto& player = fixture.player;
    player.setLoopStart(0.5);
    player.setLoopEnd(1.0);

    player.setLoopStart(1.5);
    CHECK(player.state().loopStartSeconds == 1.5);
    CHECK_FALSE(player.state().loopEndSeconds);

    player.setLoopEnd(0.7);
    CHECK(player.state().loopStartSeconds == 0.0);
    CHECK(player.state().loopEndSeconds == 0.7);
}

TEST_CASE("A session brings its backing track back", "[app][backing]") {
    const Fixture source;
    const BackingTrackState saved{
        .file = source.file,
        .positionSeconds = 0.75,
        .loopStartSeconds = 0.5,
        .loopEndSeconds = 1.0,
        .isLooping = true,
        .volumeDb = -12.0F,
    };
    BackingTrackPlayer player;

    player.restore(saved);
    CHECK(player.state().positionSeconds == 0.75); // Even before the file is read.
    waitForFile(player);
    player.prepare(deviceRate, blockSize); // The device may start later.
    const auto state = player.state();

    CHECK_FALSE(player.isPlaying());
    CHECK(state.file == saved.file);
    CHECK_THAT(state.positionSeconds, WithinAbs(0.75, 0.001));
    CHECK(state.loopStartSeconds == 0.5);
    CHECK(state.loopEndSeconds == 1.0);
    CHECK(state.isLooping);
    CHECK(state.volumeDb == -12.0F);
    player.setPlaying(true);
    CHECK(loudest(listen(player, 0.1)) > 0.1F);
}

TEST_CASE("A session keeps a backing track that can't be found", "[app][backing]") {
    Fixture fixture;
    const auto missing = fixture.file.getSiblingFile("missing.wav");

    fixture.player.restore({.file = missing, .positionSeconds = 3.0});
    const auto status = waitForFile(fixture.player);
    fixture.player.setPlaying(true);

    CHECK(status.problem == TrackProblem::missing);
    CHECK(status.file == juce::File{});
    CHECK(fixture.player.state().file == missing);
    CHECK(fixture.player.state().positionSeconds == 3.0);
    CHECK_FALSE(fixture.player.isPlaying());
}

TEST_CASE("A session without a backing track removes the current one", "[app][backing]") {
    Fixture fixture;
    fixture.player.setPlaying(true);
    listen(fixture.player, 0.1);

    fixture.player.restore({});
    listen(fixture.player, 0.1);

    CHECK(waitForFile(fixture.player).file == juce::File{});
    CHECK(fixture.player.state().file == juce::File{});
    CHECK(loudest(listen(fixture.player, 0.1)) == 0.0F);
}

TEST_CASE("Impossible positions from a session are harmless", "[app][backing]") {
    const double position = GENERATE(-5.0, 1e300, std::numeric_limits<double>::quiet_NaN());
    Fixture fixture;

    fixture.player.restore({
        .file = fixture.file,
        .positionSeconds = position,
        .loopStartSeconds = position,
        .loopEndSeconds = position,
        .isLooping = true,
    });
    waitForFile(fixture.player);
    fixture.player.setPlaying(true);
    const auto heard = listen(fixture.player, 0.3);

    CHECK(loudest(heard) <= 0.5F);
}

TEST_CASE("Backing tracks can be used while the audio thread runs", "[app][backing]") {
    Fixture fixture{44100.0, 0.5};
    auto& player = fixture.player;
    std::atomic<bool> isDone{false};
    std::atomic<bool> isTooLoud{false};
    std::thread audio{[&] {
        while (!isDone) {
            isTooLoud = isTooLoud || loudest(listen(player, 0.01)) > 0.51F;
        }
    }};

    for (int i = 0; i < 200; ++i) {
        if (i % 10 == 0) {
            player.open(fixture.file);
        }
        player.setPlaying(true);
        player.seek(0.002 * i);
        player.setLoopStart(0.001 * i);
        player.setLoopEnd(0.2 + 0.001 * i);
        player.setLooping(i % 2 == 0);
        static_cast<void>(player.status());
        juce::Thread::sleep(1);
    }
    isDone = true;
    audio.join();

    CHECK_FALSE(isTooLoud);
    CHECK(waitForFile(player).file == fixture.file);
}
