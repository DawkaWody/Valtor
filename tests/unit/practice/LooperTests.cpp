#include "tests/support/PracticeRig.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::standalone::Looper;
using valtor::standalone::LooperState;
using valtor::tests::largestStep;
using valtor::tests::PracticeRig;
using valtor::tests::SineSource;
using Command = valtor::standalone::Looper::Command;

namespace {

constexpr int second = 48000;

std::vector<float> constant(int numSamples, float value) {
    return std::vector<float>(static_cast<std::size_t>(numSamples), value);
}

/// Leaves a loop of one second with this level, playing.
void recordConstantLoop(PracticeRig& rig, float level) {
    rig.play(constant(second, level));
    rig.press(Command::next, constant(second, level));
    rig.press(Command::next, constant(second, 0.0F));
}

} // namespace

TEST_CASE("Looper repeats what was heard, to the sample", "[practice][looper]") {
    const int blockSize = GENERATE(1, 64, 333);
    PracticeRig rig{48000.0, blockSize};
    auto riff = SineSource{313.0, 0.3F}.take(second);

    rig.press(Command::next, riff);
    CHECK(rig.looper.state() == LooperState::recording);
    const auto heard = rig.press(Command::next, constant(3 * second, 0.0F));

    CHECK(rig.looper.state() == LooperState::playing);
    CHECK_THAT(rig.looper.lengthSeconds(), WithinAbs(1.0, 1e-9));
    for (const int sample : {200, 24000, 47000, 48200, 72000, 96200}) {
        const auto played = static_cast<std::size_t>(sample % second);
        CHECK_THAT(heard[static_cast<std::size_t>(sample)], WithinAbs(riff[played], 1e-6));
    }
    CHECK(rig.allocations == 0);
}

TEST_CASE("Looper joins the ends of a loop without a click", "[practice][looper]") {
    PracticeRig rig;
    // The loop doesn't fit the wave, so a plain cut would jump by up to 0.8.
    SineSource tone{100.3, 0.4F};
    rig.play(tone.take(second));
    rig.press(Command::next, tone.take(second + 131));

    const auto heard = rig.press(Command::next, constant(4 * second, 0.0F));

    const float steepest = largestStep(tone.take(second));
    // The fades themselves add a little.
    CHECK(largestStep(heard) < 1.5F * steepest);
}

TEST_CASE("Looper starts, stops and clears without a click", "[practice][looper]") {
    PracticeRig rig;
    recordConstantLoop(rig, 0.5F);
    const auto command = GENERATE(Command::stopOrPlay, Command::clear);

    const auto stopping = rig.press(command, constant(4800, 0.0F));
    CHECK(largestStep(stopping) < 0.01F);
    CHECK(stopping.back() == 0.0F);

    rig.looper.send(Command::undo); // Brings the cleared loop back.
    const auto starting = rig.press(Command::stopOrPlay, constant(4800, 0.0F));
    CHECK(largestStep(starting) < 0.01F);
    CHECK_THAT(starting.back(), WithinAbs(0.5, 1e-6));
}

TEST_CASE("Looper adds overdubs and removes the last one", "[practice][looper]") {
    PracticeRig rig;
    recordConstantLoop(rig, 0.1F);
    rig.press(Command::next, constant(second, 0.2F)); // First layer.
    rig.press(Command::next, constant(second, 0.0F));
    CHECK_THAT(rig.playSilence(second).at(24000), WithinAbs(0.3, 1e-5));

    rig.press(Command::next, constant(second, 0.4F)); // Second layer.
    rig.press(Command::next, constant(second, 0.0F));
    CHECK_THAT(rig.playSilence(second).at(24000), WithinAbs(0.7, 1e-5));

    CHECK(rig.looper.canUndo());
    const auto undone = rig.press(Command::undo, constant(second, 0.0F));
    CHECK(largestStep(undone) < 0.01F);
    CHECK_THAT(undone.at(24000), WithinAbs(0.3, 1e-5));
    CHECK_FALSE(rig.looper.canUndo());
    CHECK(rig.allocations == 0);
}

TEST_CASE("Looper keeps layering over several rounds", "[practice][looper]") {
    PracticeRig rig;
    recordConstantLoop(rig, 0.0F);

    rig.press(Command::next, constant(3 * second, 0.1F));
    rig.press(Command::next, constant(second, 0.0F));

    CHECK_THAT(rig.playSilence(second).at(24000), WithinAbs(0.3, 1e-5));
    rig.press(Command::undo, constant(second, 0.0F));
    CHECK_THAT(rig.playSilence(second).at(24000), WithinAbs(0.0, 1e-6));
}

TEST_CASE("Looper undoes a short overdub at once", "[practice][looper]") {
    PracticeRig rig;
    recordConstantLoop(rig, 0.2F);
    rig.press(Command::next, constant(64, 0.5F));

    rig.press(Command::undo, constant(2 * second, 0.0F));

    const auto heard = rig.playSilence(second);
    CHECK(rig.looper.state() == LooperState::playing);
    CHECK(std::ranges::all_of(heard, [](float value) { return std::abs(value - 0.2F) < 1e-5F; }));
}

TEST_CASE("Looper doesn't repeat its own loop into an overdub", "[practice][looper]") {
    PracticeRig rig;
    recordConstantLoop(rig, 0.2F);

    rig.press(Command::next, constant(4 * second, 0.0F));

    CHECK_THAT(rig.playSilence(second).at(24000), WithinAbs(0.2, 1e-6));
}

TEST_CASE("Looper fits loops to whole bars", "[practice][looper]") {
    constexpr int bar = 4 * 24000;
    PracticeRig rig;
    rig.metronome.setTempo(120.0);
    rig.playSilence(64);
    rig.looper.setWholeBars(true);

    SECTION("a late press shortens the loop and stays in time") {
        rig.press(Command::next, SineSource{200.0, 0.2F}.take(bar));
        rig.playSilence(4800);
        const auto heard = rig.press(Command::next, constant(2 * bar, 0.0F));

        CHECK_THAT(rig.looper.lengthSeconds(), WithinAbs(2.0, 1e-9));
        // The loop began 4800 samples ago.
        const auto riff = SineSource{200.0, 0.2F}.take(bar);
        CHECK_THAT(heard.at(5000), WithinAbs(riff.at(9800), 1e-6));
        CHECK_THAT(heard.at(5000 + bar), WithinAbs(riff.at(9800), 1e-6));
    }
    SECTION("an early press waits for the end of the bar") {
        rig.press(Command::next, constant(bar - 4800, 0.1F));
        rig.press(Command::next, constant(4736, 0.1F));
        CHECK(rig.looper.state() == LooperState::recording);
        rig.play(constant(64, 0.1F));
        CHECK(rig.looper.state() == LooperState::playing);
        CHECK_THAT(rig.looper.lengthSeconds(), WithinAbs(2.0, 1e-9));
    }
    SECTION("the metronome clicks together with the loop, whenever it is switched on") {
        rig.press(Command::next, constant(bar, 0.1F));
        rig.press(Command::next, constant(30000, 0.0F));
        rig.metronome.setOn(true);
        rig.playSilence(24000);

        const auto first =
            std::ranges::find_if(rig.clicks, [](float value) { return value != 0.0F; });
        CHECK(first - rig.clicks.begin() - 1 == 48000 - 30000);
    }
}

TEST_CASE("Looper starts with the first note and keeps its attack", "[practice][looper]") {
    PracticeRig rig;
    rig.looper.startCue().setStartOnFirstNote();
    rig.press(Command::next, constant(second, 0.0F));
    CHECK(rig.looper.state() == LooperState::waiting);
    auto note = SineSource{110.0, 0.3F}.take(second);

    rig.play(note);
    CHECK(rig.looper.state() == LooperState::recording);
    const auto played = rig.press(Command::next, constant(2 * second, 0.0F));

    // From the second round on, the loop contains the note from its first sample.
    const int length = static_cast<int>(std::lround(rig.looper.lengthSeconds() * second));
    const int lead = length - second;
    CHECK(lead > 0);
    CHECK(lead < 1000);
    const int start = length + lead;
    for (const int sample : {0, 10, 50, 100, 1000}) {
        CHECK_THAT(
            played.at(static_cast<std::size_t>(start + sample)),
            WithinAbs(note.at(static_cast<std::size_t>(sample)), 1e-6)
        );
    }
}

TEST_CASE("Looper records after a count-in without the clicks", "[practice][looper]") {
    PracticeRig rig;
    rig.metronome.setTempo(120.0);
    rig.playSilence(64);
    rig.looper.startCue().setCountInBars(1);
    rig.looper.setWholeBars(true);

    rig.press(Command::next, constant(4 * 24000, 0.0F));
    CHECK(rig.looper.state() == LooperState::waiting);
    rig.play(constant(4 * 24000, 0.1F));
    CHECK(rig.looper.state() == LooperState::recording);
    rig.press(Command::next, constant(64, 0.1F));

    CHECK(rig.looper.state() == LooperState::playing);
    CHECK_THAT(rig.playSilence(100000).at(50000), WithinAbs(0.1, 1e-6));
}

TEST_CASE("Looper ends a recording by itself when the memory is full", "[practice][looper]") {
    PracticeRig rig{8000.0, 512};
    rig.press(Command::next, constant(61 * 8000, 0.1F));

    CHECK(rig.looper.state() == LooperState::playing);
    CHECK_THAT(rig.looper.lengthSeconds(), WithinAbs(Looper::maximumSeconds, 1e-9));
}

TEST_CASE("Looper undoes and redoes layers of the longest loop", "[practice][looper]") {
    PracticeRig rig{8000.0, 16};
    rig.play(constant(8000, 0.1F));
    rig.press(Command::next, constant(61 * 8000, 0.1F));

    // The copy for the layer isn't finished when the next commands come.
    rig.press(Command::next, constant(160, 0.2F));
    rig.press(Command::next, constant(160, 0.0F));
    rig.press(Command::stopOrPlay, constant(160, 0.0F));
    rig.press(Command::stopOrPlay, constant(160, 0.0F));
    rig.press(Command::next, constant(61 * 8000, 0.0F));
    CHECK(rig.looper.state() == LooperState::overdubbing);
    rig.press(Command::undo, constant(160, 0.0F));

    const auto heard = rig.playSilence(60 * 8000);
    CHECK(std::ranges::all_of(heard, [](float value) { return value > 0.09F && value < 0.31F; }));
    CHECK(rig.allocations == 0);
}

TEST_CASE("Looper keeps a loop when the audio device restarts", "[practice][looper]") {
    PracticeRig rig;
    recordConstantLoop(rig, 0.2F);

    rig.looper.prepare(48000.0, 64);
    CHECK(rig.looper.state() == LooperState::stopped);
    CHECK_THAT(rig.press(Command::next, constant(1000, 0.0F)).back(), WithinAbs(0.2, 1e-6));

    rig.looper.prepare(44100.0, 64);
    CHECK(rig.looper.state() == LooperState::empty);
}

TEST_CASE("Looper follows its volume", "[practice][looper]") {
    PracticeRig rig;
    recordConstantLoop(rig, 0.2F);

    rig.looper.setVolumeDb(-20.0F);
    const auto quieter = rig.playSilence(4800);
    CHECK(largestStep(quieter) < 0.01F);
    CHECK_THAT(quieter.back(), WithinAbs(0.02, 1e-6));

    rig.looper.setVolumeDb(Looper::minimumVolumeDb);
    CHECK(rig.playSilence(4800).back() == 0.0F);
}

TEST_CASE("Looper survives any order of commands", "[practice][looper]") {
    PracticeRig rig{8000.0, 32};
    rig.metronome.setTempo(300.0);
    std::uint32_t random = 7;
    const auto next = [&random](std::uint32_t range) {
        random = random * 1664525U + 1013904223U;
        return (random >> 8U) % range;
    };

    for (int i = 0; i < 3000; ++i) {
        rig.looper.setWholeBars(next(2) == 0);
        rig.looper.startCue().setCountInBars(static_cast<int>(next(2)));
        rig.metronome.setOn(next(3) == 0);
        rig.looper.send(static_cast<Command>(next(4)));
        const auto heard = rig.play(constant(static_cast<int>(next(1500)), 0.001F));
        REQUIRE(std::ranges::all_of(heard, [](float value) { return std::isfinite(value); }));
    }
    CHECK(rig.allocations == 0);
}
