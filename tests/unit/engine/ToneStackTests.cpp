#include "engine/amp/ToneStack.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

using Catch::Matchers::WithinAbs;
using valtor::engine::ToneStack;
using valtor::engine::ToneStackParts;

namespace {

constexpr double sampleRate = 192000.0;

constexpr ToneStackParts parts{
    .trebleOhms = 250e3,
    .bassOhms = 250e3,
    .midOhms = 10e3,
    .slopeOhms = 100e3,
    .trebleFarads = 250e-12,
    .bassFarads = 100e-9,
    .midFarads = 47e-9,
};

struct Controls {
    double treble;
    double mid;
    double bass;
};

/// The analogue response, written out as in Yeh and Smith's paper (DAFx-06),
/// where t, m and l are the treble, mid and bass controls.
double publishedGain(const Controls& controls, double frequency) {
    const auto [t, m, l] = controls;
    const double r1 = parts.trebleOhms;
    const double r2 = parts.bassOhms;
    const double r3 = parts.midOhms;
    const double r4 = parts.slopeOhms;
    const double c1 = parts.trebleFarads;
    const double c2 = parts.bassFarads;
    const double c3 = parts.midFarads;
    const double c123 = c1 * c2 * c3;

    const double b1 = t * c1 * r1 + m * c3 * r3 + l * (c1 + c2) * r2 + (c1 + c2) * r3;
    const double b2 = t * c1 * (c2 + c3) * r1 * r4 - m * m * (c1 + c2) * c3 * r3 * r3 +
                      m * c3 * r3 * (c1 * r1 + c1 * r3 + c2 * r3) +
                      l * c1 * r2 * (c2 * r1 + c2 * r4 + c3 * r4) +
                      l * m * (c1 + c2) * c3 * r2 * r3 + c1 * r3 * (c2 * r1 + c2 * r4 + c3 * r4);
    const double b3 = c123 * (l * m * r2 * r3 * (r1 + r4) + (m - m * m) * r3 * r3 * (r1 + r4) +
                              t * (1.0 - m) * r1 * r3 * r4 + t * l * r1 * r2 * r4);
    const double a1 = c1 * r1 + (c1 + c2) * r3 + (c2 + c3) * r4 + m * c3 * r3 + l * (c1 + c2) * r2;
    const double a2 =
        m * c3 * r3 * (c1 * r1 - c2 * r4 + (c1 + c2) * r3) + l * m * (c1 + c2) * c3 * r2 * r3 -
        m * m * (c1 + c2) * c3 * r3 * r3 + l * r2 * (c1 * c2 * (r1 + r4) + (c1 + c2) * c3 * r4) +
        c1 * (c2 + c3) * r1 * r4 + c1 * c2 * r3 * (r1 + r4) + (c1 + c2) * c3 * r3 * r4;
    const double a3 = c123 * (l * m * r2 * r3 * (r1 + r4) + (m - m * m) * r3 * r3 * (r1 + r4) +
                              (1.0 - m) * r1 * r3 * r4 + l * r1 * r2 * r4);

    const std::complex<double> s{0.0, 2.0 * std::numbers::pi * frequency};
    return std::abs((s * (b1 + s * (b2 + s * b3))) / (1.0 + s * (a1 + s * (a2 + s * a3))));
}

double measuredGain(const Controls& controls, double frequency) {
    ToneStack toneStack{parts};
    toneStack.prepare(sampleRate);
    toneStack.setControls(controls.treble, controls.mid, controls.bass);
    double peak = 0.0;
    for (int i = 0; i < static_cast<int>(sampleRate) / 4; ++i) {
        const double phase = 2.0 * std::numbers::pi * frequency * i / sampleRate;
        const double output = toneStack.process(std::sin(phase));
        if (i > static_cast<int>(sampleRate) / 5) {
            peak = std::max(peak, std::abs(output));
        }
    }
    return peak;
}

} // namespace

TEST_CASE("ToneStack matches the published response of its circuit", "[engine][amp]") {
    const auto controls = GENERATE(
        Controls{.treble = 0.5, .mid = 0.5, .bass = 0.5},
        Controls{.treble = 0.9, .mid = 0.1, .bass = 0.3},
        Controls{.treble = 0.1, .mid = 0.9, .bass = 0.05},
        Controls{.treble = 1.0, .mid = 0.0, .bass = 1.0}
    );
    const double frequency = GENERATE(50.0, 400.0, 2500.0, 8000.0);
    CAPTURE(controls.treble, controls.mid, controls.bass, frequency);

    const double gain = measuredGain(controls, frequency);

    CHECK_THAT(gain, WithinAbs(publishedGain(controls, frequency), 0.003));
}

TEST_CASE("ToneStack stays calm when its controls jump", "[engine][amp]") {
    ToneStack toneStack{parts};
    toneStack.prepare(sampleRate);
    double peak = 0.0;

    for (int i = 0; i < static_cast<int>(sampleRate); ++i) {
        if (i % 64 == 0) {
            const double position = i % 128 == 0 ? 0.0 : 1.0;
            toneStack.setControls(position, position, position);
        }
        const double phase = 2.0 * std::numbers::pi * 100.0 * i / sampleRate;
        peak = std::max(peak, std::abs(toneStack.process(std::sin(phase))));
    }

    CHECK(peak < 1.1); // A passive network can't amplify.
}
