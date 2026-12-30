#include "standalone/recorder/TakeRecorder.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/SoundFiles.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using valtor::standalone::RecordingFiles;
using valtor::standalone::TakeRecorder;
using valtor::standalone::TakeWriter;
using valtor::tests::AllocationGuard;
using valtor::tests::readSound;
using valtor::tests::TemporaryFolder;
using valtor::tests::TestAudio;
using valtor::tests::toFile;
using valtor::tests::waitUntil;
using EndReason = TakeRecorder::EndReason;

namespace {

constexpr int blockSize = 64;
constexpr double sampleRate = 48000.0;

/// Never gives up by itself, however busy the computer is.
TakeRecorder::Options patient() {
    return {
        .patienceMs = 3600000,
        .freeSpace = [](const juce::File&) { return 2 * TakeWriter::reservedBytes; },
    };
}

RecordingFiles filesIn(const TemporaryFolder& folder) {
    return {
        .dry = toFile(folder.path() / "dry.wav"),
        .wet = toFile(folder.path() / "wet.wav"),
        .others = {},
    };
}

/// Plays a guitar whose samples count up through a rig that doubles them late.
class Player {
public:
    Player(TakeRecorder& takeRecorder, int latencySamples)
        : recorder(takeRecorder)
        , latency(latencySamples) {
        recorder.prepare(sampleRate, blockSize);
    }

    void playBlock() {
        std::vector<float> guitar(blockSize);
        for (std::size_t i = 0; i < guitar.size(); ++i) {
            guitar[i] = sampleAt(position + static_cast<int>(i));
        }
        TestAudio output{2, blockSize};
        for (int i = 0; i < blockSize; ++i) {
            const float sample = sampleAt(position + i - latency);
            output.channel(0)[static_cast<std::size_t>(i)] = 2.0F * sample;
            output.channel(1)[static_cast<std::size_t>(i)] = -sample;
        }
        const auto block = output.block();
        {
            const AllocationGuard guard;
            recorder.beforeRig(guitar);
            recorder.afterRig(block);
            allocations += guard.allocationCount();
        }
        position += blockSize;
    }

    void playSeconds(double seconds) {
        REQUIRE(waitUntil([&] {
            playBlock();
            return recorder.seconds() >= seconds || !recorder.isRecording();
        }));
    }

    void playUntilFinished() {
        REQUIRE(waitUntil([&] {
            playBlock();
            return !recorder.isRecording();
        }));
    }

    int allocations = 0;

private:
    static float sampleAt(int index) { return static_cast<float>(index) / 1048576.0F; }

    TakeRecorder& recorder;
    int latency;
    int position = 1000;
};

} // namespace

TEST_CASE("TakeRecorder writes the guitar and the late rig in time", "[app][recorder]") {
    const TemporaryFolder folder;
    TakeRecorder recorder{patient()};
    constexpr int latency = 150;
    Player player{recorder, latency};

    recorder.start(filesIn(folder), latency);
    player.playSeconds(0.2);
    recorder.stop();
    player.playUntilFinished();

    const auto result = recorder.takeResult();
    const auto dry = readSound(filesIn(folder).dry);
    const auto wet = readSound(filesIn(folder).wet);
    REQUIRE((result && dry.size() == 1 && wet.size() == 2));
    CHECK(result->reason == EndReason::stopped);
    CHECK(juce::roundToInt(result->seconds * sampleRate) == static_cast<int>(dry[0].size()));
    REQUIRE(dry[0].size() == wet[0].size());
    CHECK(dry[0].size() >= 9600);
    std::size_t numWrong = 0;
    for (std::size_t i = 0; i < dry[0].size(); ++i) {
        const bool isContinuous = i == 0 || dry[0][i] > dry[0][i - 1];
        const bool isInTime = juce::exactlyEqual(wet[0][i], 2.0F * dry[0][i]) &&
                              juce::exactlyEqual(wet[1][i], -dry[0][i]);
        numWrong += isContinuous && isInTime ? 0 : 1;
    }
    CHECK(numWrong == 0);
    CHECK_FALSE(recorder.takeResult());
}

TEST_CASE("TakeRecorder allocates nothing on the audio thread", "[app][recorder]") {
    const TemporaryFolder folder;
    TakeRecorder recorder{patient()};
    Player player{recorder, 10};

    recorder.start(filesIn(folder), 10);
    player.playSeconds(0.1);
    recorder.stop();
    player.playUntilFinished();

    CHECK(player.allocations == 0);
}

TEST_CASE("TakeRecorder leaves readable files on the disk while recording", "[app][recorder]") {
    const TemporaryFolder folder;
    TakeRecorder recorder{patient()};
    Player player{recorder, 0};
    recorder.start(filesIn(folder), 0);
    player.playSeconds(1.5);

    // As after a crash: nobody has finished the files.
    const bool isReadable = waitUntil([&] {
        const auto dry = readSound(filesIn(folder).dry);
        const auto wet = readSound(filesIn(folder).wet);
        return dry.size() == 1 && wet.size() == 2 && dry[0].size() >= 48000 &&
               wet[0].size() >= 48000;
    });

    CHECK(recorder.isRecording());
    CHECK(isReadable);
}

TEST_CASE("TakeRecorder keeps what it has when the device changes", "[app][recorder]") {
    const TemporaryFolder folder;
    TakeRecorder recorder{patient()};
    Player player{recorder, 32};
    recorder.start(filesIn(folder), 32);
    player.playSeconds(0.1);

    recorder.prepare(44100.0, blockSize);
    REQUIRE(waitUntil([&] { return !recorder.isRecording(); }));

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->reason == EndReason::audioStopped);
    CHECK(result->seconds >= 0.09);
    CHECK(readSound(filesIn(folder).dry)[0].size() == readSound(filesIn(folder).wet)[0].size());
}

TEST_CASE("TakeRecorder ends when no sound arrives any more", "[app][recorder]") {
    const TemporaryFolder folder;
    auto options = patient();
    options.patienceMs = 50;
    TakeRecorder recorder{options};
    recorder.prepare(sampleRate, blockSize);

    recorder.start(filesIn(folder), 0);
    REQUIRE(waitUntil([&] { return !recorder.isRecording(); }));

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->reason == EndReason::audioStopped);
    CHECK(result->seconds <= 0.0);
}

TEST_CASE("TakeRecorder ends before the disk is full", "[app][recorder]") {
    const TemporaryFolder folder;
    auto options = patient();
    std::atomic<int> numChecks{0};
    options.freeSpace = [&numChecks](const juce::File&) {
        return TakeWriter::reservedBytes + (++numChecks > 2 ? -1 : 1);
    };
    TakeRecorder recorder{options};
    Player player{recorder, 0};

    recorder.start(filesIn(folder), 0);
    player.playUntilFinished();

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->reason == EndReason::diskFull);
    CHECK(result->seconds >= 1.0);
    CHECK_FALSE(readSound(filesIn(folder).wet).empty());
}

TEST_CASE("TakeRecorder reports files that can't be written", "[app][recorder]") {
    const TemporaryFolder folder;
    TakeRecorder recorder{patient()};
    Player player{recorder, 0};

    recorder.start(
        {.dry = toFile(folder.path() / "missing" / "dry.wav"),
         .wet = toFile(folder.path() / "wet.wav"),
         .others = {}},
        0
    );
    player.playUntilFinished();

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->reason == EndReason::writingFailed);
}

#if JUCE_LINUX
TEST_CASE("TakeRecorder notices when the disk refuses the sound", "[app][recorder]") {
    const TemporaryFolder folder;
    // This device opens like a file and is always full.
    std::filesystem::create_symlink("/dev/full", folder.path() / "wet.wav");
    TakeRecorder recorder{patient()};
    Player player{recorder, 0};

    recorder.start(filesIn(folder), 0);
    player.playUntilFinished();

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->reason == EndReason::writingFailed);
}
#endif

TEST_CASE("TakeRecorder finishes without audio when the app closes", "[app][recorder]") {
    const TemporaryFolder folder;
    TakeRecorder recorder{patient()};
    Player player{recorder, 0};
    recorder.start(filesIn(folder), 0);
    player.playSeconds(0.1);

    recorder.finishWithoutAudio();

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->seconds >= 0.1);
    CHECK(readSound(filesIn(folder).dry)[0].size() >= 4800);
}
