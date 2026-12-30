#include "standalone/practice/StartCue.h"
#include "tests/support/PracticeRig.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using valtor::standalone::Metronome;
using valtor::standalone::StartCue;
using valtor::tests::SineSource;

namespace {

/// A tool in front of the metronome that waits for its start, like a recorder.
class WaitingTool {
public:
    explicit WaitingTool(int maximumBlock)
        : blockSize(maximumBlock) {
        cue.prepare(48000.0);
        metronome.setTempo(120.0);
        metronome.prepare(48000.0, blockSize);
    }

    /// Returns the sample since the start of this call at which recording began.
    std::optional<int> run(std::vector<float> guitar, bool shouldArm) {
        std::optional<int> result;
        std::vector<float> output(guitar.size());
        for (std::size_t start = 0; start < guitar.size();) {
            const auto length =
                std::min(static_cast<std::size_t>(blockSize), guitar.size() - start);
            if (shouldArm && start == 0) {
                cue.arm();
            }
            if (const auto found = cue.findStart(std::span{guitar}.subspan(start, length))) {
                result = static_cast<int>(start) + *found;
            }
            const std::array<float*, 1> channel{&output[start]};
            metronome.afterRig({channel.data(), 1, static_cast<int>(length)});
            start += length;
        }
        heard = std::move(output);
        return result;
    }

    std::optional<int> runSilence(int numSamples, bool shouldArm) {
        return run(std::vector<float>(static_cast<std::size_t>(numSamples)), shouldArm);
    }

    [[nodiscard]] bool hasClickAt(int sample) const {
        const auto start = heard.begin() + sample;
        return std::any_of(start + 1, start + 100, [](float value) { return value != 0.0F; });
    }

    Metronome metronome;
    StartCue cue{metronome};
    int blockSize;
    std::vector<float> heard;
};

constexpr int bar = 4 * 24000;

} // namespace

TEST_CASE("StartCue starts at once without a count-in", "[practice][start]") {
    WaitingTool tool{64};

    CHECK(tool.runSilence(1000, true) == 0);
    CHECK_FALSE(tool.cue.isArmed());
}

TEST_CASE("StartCue counts in whole bars with clicks", "[practice][start]") {
    const int blockSize = GENERATE(1, 100, 4096);
    const int bars = GENERATE(1, 2);
    WaitingTool tool{blockSize};
    tool.cue.setCountInBars(bars);

    CHECK(tool.runSilence(bars * bar + 5000, true) == bars * bar);
    CHECK(tool.hasClickAt(0));
    CHECK(tool.hasClickAt(bars * bar - 24000));
    CHECK_FALSE(tool.hasClickAt(bars * bar)); // The metronome itself is off.
}

TEST_CASE("StartCue shows the beats that are left", "[practice][start]") {
    WaitingTool tool{100};
    tool.cue.setCountInBars(1);

    tool.runSilence(12000, true);
    CHECK(tool.cue.beatsLeft() == 4);
    tool.runSilence(24000, false);
    CHECK(tool.cue.beatsLeft() == 3);
    tool.runSilence(48000, false);
    CHECK(tool.cue.beatsLeft() == 1);
    tool.runSilence(24000, false);
    CHECK(tool.cue.beatsLeft() == 0);
}

TEST_CASE("StartCue counts from the bar lines of a running metronome", "[practice][start]") {
    WaitingTool tool{100};
    tool.cue.setCountInBars(1);
    tool.metronome.setOn(true);

    SECTION("shortly after a line, this bar counts") {
        tool.runSilence(2000, false);
        CHECK(tool.runSilence(2 * bar, true) == bar - 2000);
    }
    SECTION("later, the next bar counts") {
        tool.runSilence(30000, false);
        CHECK(tool.runSilence(2 * bar, true) == 2 * bar - 30000);
    }
}

TEST_CASE("StartCue can be cancelled", "[practice][start]") {
    WaitingTool tool{100};
    tool.cue.setCountInBars(1);
    tool.runSilence(12000, true);

    tool.cue.cancel();

    CHECK_FALSE(tool.runSilence(2 * bar, false));
    CHECK_FALSE(tool.hasClickAt(12000));
    CHECK(tool.cue.beatsLeft() == 0);
}

TEST_CASE("StartCue starts just before the first note", "[practice][start]") {
    WaitingTool tool{64};
    tool.cue.setStartOnFirstNote();
    CHECK_FALSE(tool.runSilence(48000, true));
    std::vector<float> guitar(20000);
    std::ranges::copy(SineSource{110.0, 0.3F}.take(10000), guitar.begin() + 10000);

    const auto start = tool.run(guitar, false);

    REQUIRE(start);
    CHECK(*start <= 10000);
    CHECK(*start > 9000);
}
