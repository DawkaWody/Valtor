#include "tests/support/PracticeRig.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::standalone::Metronome;
using valtor::standalone::TempoGrid;
using valtor::tests::AllocationGuard;
using valtor::tests::PracticeRig;
using valtor::tests::TestAudio;

namespace {

/// Where clicks begin. A click starts at zero, so this is one sample late.
std::vector<int> clickStarts(const std::vector<float>& sound) {
    constexpr int shortestGap = 4000;
    std::vector<int> starts;
    int silence = shortestGap;
    for (std::size_t i = 0; i < sound.size(); ++i) {
        if (sound[i] == 0.0F) {
            ++silence;
            continue;
        }
        if (silence >= shortestGap) {
            starts.push_back(static_cast<int>(i) - 1);
        }
        silence = 0;
    }
    return starts;
}

} // namespace

TEST_CASE("Metronome clicks exactly on the beat at any block size", "[practice][metronome]") {
    const int blockSize = GENERATE(1, 7, 64, 1024, 48000);
    PracticeRig rig{48000.0, blockSize};
    rig.metronome.setOn(true);
    rig.metronome.setTempo(120.0);
    rig.playSilence(blockSize); // The new tempo starts with the next block.
    rig.metronome.setOn(false);
    rig.playSilence(48000);
    rig.metronome.setOn(true);

    rig.playSilence(120000);

    CHECK(clickStarts(rig.clicks) == std::vector{0, 24000, 48000, 72000, 96000});
    CHECK(rig.allocations == 0);
}

TEST_CASE("Metronome accents the first beat of a bar", "[practice][metronome]") {
    PracticeRig rig;
    rig.metronome.setBeatsPerBar(3);
    rig.metronome.setTempo(120.0);
    rig.playSilence(64);
    rig.metronome.setOn(true);

    rig.playSilence(4 * 24000);

    const auto peakOfBeat = [&rig](std::ptrdiff_t beat) {
        const auto start = rig.clicks.begin() + 24000 * beat;
        return *std::max_element(start, start + 2000);
    };
    CHECK(peakOfBeat(0) > 1.3F * peakOfBeat(1));
    CHECK_THAT(peakOfBeat(2), WithinAbs(peakOfBeat(1), 1e-6));
    CHECK_THAT(peakOfBeat(3), WithinAbs(peakOfBeat(0), 1e-6));
}

TEST_CASE("TempoGrid is steady for hours", "[practice][metronome]") {
    TempoGrid grid;
    grid.set(44100.0, 133.0, 7);
    const int beat = grid.samplesPerBeat();
    const int samples = 2 * 3600 * 44100;
    long long numBeats = 0;
    bool isEven = true;

    for (int i = 0; i < samples; ++i) {
        if (grid.isOnBeat()) {
            isEven = isEven && i == numBeats * beat;
            ++numBeats;
        }
        grid.advance();
    }

    CHECK(isEven);
    // Two hours at 133 beats per minute, up to the accuracy of a sound card.
    CHECK_THAT(static_cast<double>(numBeats), WithinAbs(133.0 * 120.0, 1.0));
}

TEST_CASE("TempoGrid keeps the place in the beat when the tempo changes", "[practice][metronome]") {
    TempoGrid grid;
    grid.set(48000.0, 120.0, 4);
    grid.setPosition(24000 + 12000);

    grid.set(48000.0, 60.0, 4);

    CHECK(grid.currentBeat() == 1);
    CHECK(grid.position() == 48000 + 24000);
}

TEST_CASE("Metronome is silent when off or turned down", "[practice][metronome]") {
    PracticeRig rig;

    rig.playSilence(48000);
    CHECK(clickStarts(rig.clicks).empty());

    rig.metronome.setVolumeDb(Metronome::minimumVolumeDb);
    rig.playSilence(4800);
    rig.metronome.setOn(true);
    rig.playSilence(48000);
    CHECK(clickStarts(rig.clicks).empty());
}

TEST_CASE("Metronome accepts extreme settings", "[practice][metronome]") {
    const double sampleRate = GENERATE(8000.0, 44100.0, 192000.0);
    PracticeRig rig{sampleRate, 512};
    rig.metronome.setOn(true);
    for (const double tempo : {0.0, 1e9, -5.0, 300.0}) {
        rig.metronome.setTempo(tempo);
        rig.metronome.setBeatsPerBar(tempo > 100.0 ? 1000 : -1);
        rig.metronome.setVolumeDb(1000.0F);
        rig.playSilence(20000);
        CHECK(std::ranges::all_of(rig.clicks, [](float s) { return std::abs(s) <= 2.0F; }));
    }
    CHECK(rig.allocations == 0);
}
