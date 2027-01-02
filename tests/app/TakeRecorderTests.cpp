#include "standalone/recorder/TakeRecorder.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/SoundFiles.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TestAudio.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <utility>
#include <vector>

using valtor::standalone::Metronome;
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

/// Samples that count up, so that every one can be told from its neighbours.
float countUp(int position) {
    return static_cast<float>(1000 + position) / 1048576.0F;
}

/// Plays a guitar through a rig that doubles it late, and says where a recording goes.
class Player {
public:
    Player(
        TakeRecorder& takeRecorder,
        int latencySamples,
        RecordingFiles recordingFiles,
        std::function<float(int)> guitarSound = countUp
    )
        : recorder(takeRecorder)
        , latency(latencySamples)
        , files(std::move(recordingFiles))
        , sampleAt(std::move(guitarSound)) {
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
        if (hasFiles && recorder.needsFiles()) {
            recorder.provideFiles(files);
        }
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
    /// Whether the recorder gets its files as soon as it needs them.
    bool hasFiles = true;

private:
    TakeRecorder& recorder;
    int latency;
    RecordingFiles files;
    std::function<float(int)> sampleAt;
    int position = 0;
};

} // namespace

TEST_CASE("TakeRecorder writes the guitar and the late rig in time", "[app][recorder]") {
    const TemporaryFolder folder;
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    constexpr int latency = 150;
    Player player{recorder, latency, filesIn(folder)};

    recorder.start(latency);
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
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    Player player{recorder, 10, filesIn(folder)};

    recorder.start(10);
    player.playSeconds(0.1);
    recorder.stop();
    player.playUntilFinished();

    CHECK(player.allocations == 0);
}

TEST_CASE("TakeRecorder leaves readable files on the disk while recording", "[app][recorder]") {
    const TemporaryFolder folder;
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    Player player{recorder, 0, filesIn(folder)};
    recorder.start(0);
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
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    Player player{recorder, 32, filesIn(folder)};
    recorder.start(32);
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
    Metronome metronome;
    TakeRecorder recorder{metronome, options};
    recorder.prepare(sampleRate, blockSize);

    recorder.start(0);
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
    Metronome metronome;
    TakeRecorder recorder{metronome, options};
    Player player{recorder, 0, filesIn(folder)};

    recorder.start(0);
    player.playUntilFinished();

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->reason == EndReason::diskFull);
    CHECK(result->seconds >= 1.0);
    CHECK_FALSE(readSound(filesIn(folder).wet).empty());
}

TEST_CASE("TakeRecorder reports files that can't be written", "[app][recorder]") {
    const TemporaryFolder folder;
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    auto files = filesIn(folder);
    files.dry = toFile(folder.path() / "missing" / "dry.wav");
    Player player{recorder, 0, files};

    recorder.start(0);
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
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    Player player{recorder, 0, filesIn(folder)};

    recorder.start(0);
    player.playUntilFinished();

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->reason == EndReason::writingFailed);
}
#endif

TEST_CASE("TakeRecorder finishes without audio when the app closes", "[app][recorder]") {
    const TemporaryFolder folder;
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    Player player{recorder, 0, filesIn(folder)};
    recorder.start(0);
    player.playSeconds(0.1);

    recorder.finishWithoutAudio();

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->seconds >= 0.1);
    CHECK(readSound(filesIn(folder).dry)[0].size() >= 4800);
}

TEST_CASE("TakeRecorder keeps the attack of the first note in both files", "[app][recorder]") {
    // Shorter and longer than a block, and longer than the detector looks back.
    const int latency = GENERATE(0, 150, 5000);
    constexpr int noteBegin = 30011;
    const auto guitar = [](int position) {
        const auto place = static_cast<double>(position - noteBegin);
        return place < 0.0 ? 0.0F : static_cast<float>(0.3 * std::cos(place * 0.06));
    };
    const TemporaryFolder folder;
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    Player player{recorder, latency, filesIn(folder), guitar};
    recorder.startCue().setStartOnFirstNote();

    recorder.start(latency);
    player.playSeconds(0.2);
    recorder.stop();
    player.playUntilFinished();

    const auto dry = readSound(filesIn(folder).dry);
    const auto wet = readSound(filesIn(folder).wet);
    REQUIRE((dry.size() == 1 && wet.size() == 2 && dry[0].size() == wet[0].size()));
    const auto attack = std::ranges::find(dry[0], guitar(noteBegin));
    REQUIRE(attack != dry[0].end());
    CHECK(attack - dry[0].begin() <= 2400);
    std::size_t numWrong = 0;
    const auto offset = static_cast<int>(attack - dry[0].begin());
    for (std::size_t i = 0; i < dry[0].size(); ++i) {
        const float expected = guitar(noteBegin - offset + static_cast<int>(i));
        const bool isRight = juce::exactlyEqual(dry[0][i], expected) &&
                             juce::exactlyEqual(wet[0][i], 2.0F * expected);
        numWrong += isRight ? 0 : 1;
    }
    CHECK(numWrong == 0);
    CHECK(player.allocations == 0);
}

TEST_CASE("TakeRecorder loses nothing while it has no files yet", "[app][recorder]") {
    const TemporaryFolder folder;
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    Player player{recorder, 150, filesIn(folder)};
    player.hasFiles = false;

    recorder.start(150);
    player.playSeconds(1.0);
    recorder.stop();
    for (int block = 0; block < 10; ++block) {
        player.playBlock();
    }
    REQUIRE(recorder.isRecording());
    REQUIRE(recorder.needsFiles());
    recorder.provideFiles(filesIn(folder));
    REQUIRE(waitUntil([&] { return !recorder.isRecording(); }));

    const auto dry = readSound(filesIn(folder).dry);
    REQUIRE(dry.size() == 1);
    CHECK(dry[0].size() >= 48000);
    CHECK(juce::exactlyEqual(dry[0].front(), countUp(0)));
}

TEST_CASE("TakeRecorder writes nothing if it is stopped while it waits", "[app][recorder]") {
    const TemporaryFolder folder;
    Metronome metronome;
    TakeRecorder recorder{metronome, patient()};
    Player player{recorder, 0, filesIn(folder), [](int) { return 0.0F; }};
    recorder.startCue().setStartOnFirstNote();

    recorder.start(0);
    player.playBlock();
    REQUIRE(recorder.isWaiting());
    recorder.stop();
    player.playUntilFinished();

    const auto result = recorder.takeResult();
    REQUIRE(result);
    CHECK(result->reason == EndReason::stopped);
    CHECK(result->seconds <= 0.0);
    CHECK(std::filesystem::is_empty(folder.path()));
}

TEST_CASE("TakeRecorder waits for a note as long as there is sound", "[app][recorder]") {
    const TemporaryFolder folder;
    auto options = patient();
    options.patienceMs = 200;
    Metronome metronome;
    TakeRecorder recorder{metronome, options};
    Player player{recorder, 0, filesIn(folder), [](int) { return 0.0F; }};
    recorder.startCue().setStartOnFirstNote();
    recorder.start(0);

    const auto begin = juce::Time::getMillisecondCounter();
    REQUIRE(waitUntil([&] {
        player.playBlock();
        return juce::Time::getMillisecondCounter() - begin > 600;
    }));

    CHECK(recorder.isWaiting());
}
