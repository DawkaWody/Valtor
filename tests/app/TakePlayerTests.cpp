#include "standalone/recorder/TakePlayer.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/SoundFiles.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

using Catch::Matchers::WithinAbs;
using valtor::standalone::TakePlayer;
using valtor::tests::AllocationGuard;
using valtor::tests::TemporaryFolder;
using valtor::tests::TestAudio;
using valtor::tests::toFile;
using valtor::tests::waitUntil;
using valtor::tests::writeSound;
using Mode = TakePlayer::Mode;

namespace {

constexpr int blockSize = 64;
constexpr double sampleRate = 48000.0;
constexpr float guitarLevel = 0.25F;

/// Plays a steady guitar and collects what the rig and the listener get.
class Listener {
public:
    explicit Listener(TakePlayer& takePlayer)
        : player(takePlayer) {
        player.prepare(sampleRate, blockSize);
    }

    void playBlock() {
        std::vector<float> guitar(blockSize, guitarLevel);
        TestAudio output{2, blockSize};
        const auto block = output.block();
        {
            const AllocationGuard guard;
            player.beforeRig(guitar);
            player.afterRig(block);
            allocations += guard.allocationCount();
        }
        toRig.insert(toRig.end(), guitar.begin(), guitar.end());
        left.insert(left.end(), output.channel(0).begin(), output.channel(0).end());
        right.insert(right.end(), output.channel(1).begin(), output.channel(1).end());
    }

    /// Slowly enough that the disk thread can keep up.
    void playUntilEnd() {
        REQUIRE(waitUntil([this] {
            playBlock();
            return !player.isPlaying();
        }));
    }

    void waitForSound() {
        REQUIRE(waitUntil([this] {
            playBlock();
            return player.positionSeconds() > 0.02;
        }));
    }

    std::vector<float> toRig;
    std::vector<float> left;
    std::vector<float> right;
    int allocations = 0;

private:
    TakePlayer& player;
};

std::vector<float> constant(int length, float value) {
    return std::vector<float>(static_cast<std::size_t>(length), value);
}

} // namespace

TEST_CASE("TakePlayer sends the dry take to the rig instead of the guitar", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto file = toFile(folder.path() / "dry.wav");
    writeSound(file, {constant(9600, -0.5F)}, sampleRate);
    TakePlayer player;
    Listener listener{player};

    player.play(file, Mode::throughRig);
    listener.playUntilEnd();
    listener.playBlock();

    const auto numFull = std::ranges::count(listener.toRig, -0.5F);
    CHECK(numFull > 8000);
    CHECK(numFull <= 9600);
    CHECK_THAT(listener.toRig.back(), WithinAbs(guitarLevel, 1e-6));
    CHECK(std::ranges::all_of(listener.left, [](float sample) { return sample == 0.0F; }));
    CHECK(listener.allocations == 0);
}

TEST_CASE("TakePlayer plays the recorded sound with a silent guitar", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto file = toFile(folder.path() / "wet.wav");
    writeSound(file, {constant(9600, 0.5F), constant(9600, -0.75F)}, sampleRate);
    TakePlayer player;
    Listener listener{player};

    player.play(file, Mode::asRecorded);
    listener.playUntilEnd();

    CHECK(std::ranges::count(listener.left, 0.5F) > 8000);
    CHECK(std::ranges::count(listener.right, -0.75F) > 8000);
    CHECK(std::ranges::count(listener.toRig, 0.0F) > 8000);
    CHECK(listener.allocations == 0);
}

TEST_CASE("TakePlayer repeats a take in a loop until it is stopped", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto file = toFile(folder.path() / "dry.wav");
    writeSound(file, {constant(4800, 0.5F)}, sampleRate);
    TakePlayer player;
    player.setLooping(true);
    Listener listener{player};

    player.play(file, Mode::throughRig);
    REQUIRE(waitUntil([&] {
        listener.playBlock();
        return std::ranges::count(listener.toRig, 0.5F) > 14400;
    }));
    CHECK(player.isPlaying());
    CHECK(player.positionSeconds() < 0.1);
    player.stop();
    listener.playUntilEnd();
    listener.playBlock();

    CHECK_THAT(listener.toRig.back(), WithinAbs(guitarLevel, 1e-6));
}

TEST_CASE("TakePlayer fades instead of clicking", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto file = toFile(folder.path() / "dry.wav");
    writeSound(file, {constant(48000, 0.5F)}, sampleRate);
    TakePlayer player;
    Listener listener{player};
    player.play(file, Mode::throughRig);
    listener.waitForSound();

    player.stop();
    listener.playUntilEnd();
    listener.playBlock();

    float largestStep = 0.0F;
    for (std::size_t i = 1; i < listener.toRig.size(); ++i) {
        largestStep = std::max(largestStep, std::abs(listener.toRig[i] - listener.toRig[i - 1]));
    }
    CHECK(largestStep < 0.02F);
}

TEST_CASE("TakePlayer keeps the pitch of a take from another sample rate", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto file = toFile(folder.path() / "dry.wav");
    constexpr double fileRate = 44100.0;
    constexpr double frequency = 1000.0;
    std::vector<float> sine(44100);
    for (std::size_t i = 0; i < sine.size(); ++i) {
        const double phase = 2.0 * std::numbers::pi * frequency * static_cast<double>(i) / fileRate;
        sine[i] = static_cast<float>(0.5 * std::sin(phase));
    }
    writeSound(file, {sine}, fileRate);
    TakePlayer player;
    Listener listener{player};

    player.play(file, Mode::throughRig);
    listener.playUntilEnd();

    int numRises = 0;
    for (std::size_t i = 1; i < listener.toRig.size(); ++i) {
        numRises += listener.toRig[i - 1] < 0.0F && listener.toRig[i] >= 0.0F ? 1 : 0;
    }
    CHECK(std::abs(numRises - 1000) <= 5);
}

TEST_CASE("TakePlayer reports a file that can't be read", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto damaged = toFile(folder.path() / "dry.wav");
    REQUIRE(damaged.replaceWithText("RIFF and nothing more"));
    TakePlayer player;
    Listener listener{player};

    player.play(damaged, Mode::throughRig);
    listener.playUntilEnd();

    CHECK(player.takeFailure());
    CHECK_FALSE(player.takeFailure());
    CHECK_THAT(listener.toRig.back(), WithinAbs(guitarLevel, 1e-6));
}

TEST_CASE("TakePlayer closes its file when no audio runs", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto file = toFile(folder.path() / "dry.wav");
    writeSound(file, {constant(48000, 0.5F)}, sampleRate);
    TakePlayer player;
    Listener listener{player};
    player.play(file, Mode::asRecorded);
    listener.waitForSound();

    player.stopAndClose(); // No block is played any more.
    CHECK_FALSE(player.isPlaying());
    listener.playBlock();

    CHECK_THAT(listener.toRig.back(), WithinAbs(guitarLevel, 1e-6));
    CHECK_THAT(listener.left.back(), WithinAbs(0.0, 1e-6));
}

TEST_CASE("TakePlayer obeys a stop right after play", "[app][recorder]") {
    const TemporaryFolder folder;
    const auto file = toFile(folder.path() / "dry.wav");
    writeSound(file, {constant(480000, 0.5F)}, sampleRate);
    TakePlayer player;
    Listener listener{player};

    player.play(file, Mode::throughRig);
    player.stop();
    listener.playUntilEnd();

    CHECK(std::ranges::count(listener.toRig, 0.5F) == 0);
}
