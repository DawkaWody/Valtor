#include "engine/analysis/MusicalNote.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using Catch::Matchers::WithinAbs;
using valtor::engine::noteForFrequency;

TEST_CASE("Frequencies are matched to the nearest note", "[engine][analysis]") {
    struct Example {
        double frequency;
        std::string_view name;
        int octave;
    };

    const auto example = GENERATE(
        Example{440.0, "A", 4},
        Example{82.41, "E", 2},
        Example{61.74, "B", 1},
        Example{30.87, "B", 0},
        Example{261.63, "C", 4},
        Example{246.94, "B", 3},
        Example{369.99, "F#", 4},
        Example{15.43, "B", -1}
    );
    CAPTURE(example.frequency);

    const auto note = noteForFrequency(example.frequency);

    CHECK(note.name == example.name);
    CHECK(note.octave == example.octave);
    CHECK_THAT(note.cents, WithinAbs(0.0, 0.7));
}

TEST_CASE("Cents tell how far a sound is from its note", "[engine][analysis]") {
    const auto sharp = noteForFrequency(440.0 * std::exp2(30.0 / 1200.0));
    const auto flat = noteForFrequency(440.0 * std::exp2(-30.0 / 1200.0));

    CHECK(sharp.name == "A");
    CHECK_THAT(sharp.cents, WithinAbs(30.0, 0.01));
    CHECK(flat.name == "A");
    CHECK_THAT(flat.cents, WithinAbs(-30.0, 0.01));
}

TEST_CASE("The reference pitch can be changed", "[engine][analysis]") {
    const auto note = noteForFrequency(432.0, 432.0);

    CHECK(note.name == "A");
    CHECK(note.octave == 4);
    CHECK_THAT(note.cents, WithinAbs(0.0, 0.001));
}
