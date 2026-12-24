#include "tests/support/TestAudio.h"
#include "ui/components/TunerView.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::engine::SampleTap;
using valtor::tests::TestAudio;
using valtor::ui::TunerView;

namespace {

constexpr double sampleRate = 48000.0;

void play(SampleTap& tap, float frequency, float amplitude) {
    TestAudio audio{1, 16384};
    audio.fillWithSine(frequency, amplitude, sampleRate);
    tap.push(audio.channel(0));
}

} // namespace

TEST_CASE("TunerView shows the note that is played", "[app][tuner]") {
    SampleTap tap;
    TunerView tuner{{.samples = tap, .sampleRate = [] { return sampleRate; }}};

    play(tap, 82.41F, 0.3F);
    tuner.update();

    REQUIRE(tuner.shownNote().has_value());
    CHECK(tuner.shownNote()->name == "E");
    CHECK(tuner.shownNote()->octave == 2);
    CHECK_THAT(tuner.shownNote()->cents, WithinAbs(0.0, 1.0));
}

TEST_CASE("TunerView keeps the last note for a moment, then clears it", "[app][tuner]") {
    SampleTap tap;
    TunerView tuner{{.samples = tap, .sampleRate = [] { return sampleRate; }}};
    play(tap, 110.0F, 0.3F);
    tuner.update();
    play(tap, 110.0F, 0.0F);

    tuner.update();
    CHECK(tuner.shownNote().has_value());
    for (int i = 0; i < 40; ++i) {
        tuner.update();
    }
    CHECK_FALSE(tuner.shownNote().has_value());
}

TEST_CASE("TunerView waits while no audio device is running", "[app][tuner]") {
    const SampleTap tap;
    TunerView tuner{{.samples = tap, .sampleRate = [] { return 0.0; }}};

    tuner.update();

    CHECK_FALSE(tuner.shownNote().has_value());
}
