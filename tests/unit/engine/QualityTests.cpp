// What the quality modes change, measured on the units that have them.

#include "engine/dsp/QualityFade.h"
#include "engine/units/amp/CustomAmpUnit.h"
#include "engine/units/amp/ModernHighGainAmpUnit.h"
#include "engine/units/amp/SparklingCleanAmpUnit.h"
#include "engine/units/drive/CleanBoostUnit.h"
#include "engine/units/drive/HardClipDistortionUnit.h"
#include "engine/units/drive/MidPushOverdriveUnit.h"
#include "engine/units/drive/RoundFuzzUnit.h"
#include "tests/support/ToneAnalysis.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>

using Catch::Matchers::WithinAbs;
using namespace valtor::engine;
using namespace valtor::tests;

namespace {

constexpr double sampleRate = 48000.0;
constexpr ProcessSpec spec{
    .sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 1
};

/// A low and a high note together.
TestAudio twoNotes(int numSamples) {
    TestAudio audio{1, numSamples};
    for (int i = 0; i < numSamples; ++i) {
        const double angle = 2.0 * std::numbers::pi * i / sampleRate;
        audio.channel(0)[static_cast<std::size_t>(i)] =
            static_cast<float>(0.3 * std::sin(220.0 * angle) + 0.1 * std::sin(3520.0 * angle));
    }
    return audio;
}

template <typename TestedUnit>
std::vector<float> playAt(Quality quality, const Tone& tone) {
    TestedUnit unit;
    unit.prepare(spec);
    unit.setQuality(quality);
    return playTone(unit, tone);
}

/// All harmonics above half the sample rate that fold back into the audible range,
/// compared with the note.
double aliasDb(const std::vector<float>& output, double frequency) {
    double sumOfSquares = 0.0;
    for (int harmonic = 2; harmonic < 200; ++harmonic) {
        const double original = harmonic * frequency;
        const double folded = std::abs(original - sampleRate * std::round(original / sampleRate));
        if (original > sampleRate / 2.0 && folded < 20000.0) {
            const double amplitude = amplitudeAt(output, folded, sampleRate);
            sumOfSquares += amplitude * amplitude;
        }
    }
    return decibels(std::sqrt(sumOfSquares) / amplitudeAt(output, frequency, sampleRate));
}

/// With the knob that adds the most distortion turned up.
template <typename TestedUnit>
double aliasAt(Quality quality, const Tone& tone) {
    TestedUnit unit;
    unit.prepare(spec);
    unit.setParameter(0, 10.0F);
    unit.setQuality(quality);
    return aliasDb(playTone(unit, tone), tone.frequency);
}

using Approved = std::array<float, 16>;

/// Every 300th sample of twoNotes(4800), played by the version that the user
/// approved by ear (commit 1118e5d), before there were quality modes.
template <typename TestedUnit>
constexpr Approved approved{};

template <>
constexpr Approved approved<SparklingCleanAmpUnit>{
    -0.00143321359F,
    -0.303500056F,
    -0.134663254F,
    -0.024929883F,
    -0.334088624F,
    -0.00202977611F,
    -0.163212985F,
    -0.27469939F,
    0.0374251679F,
    -0.291579664F,
    -0.136208743F,
    -0.0299802162F,
    -0.33885473F,
    -0.00514413044F,
    -0.164905459F,
    -0.275288135F,
};

template <>
constexpr Approved approved<MidPushOverdriveUnit>{
    0.0877259374F,
    -0.156990841F,
    0.168711692F,
    -0.0409098379F,
    -0.0713631734F,
    0.173473537F,
    -0.15052627F,
    0.0667413473F,
    0.0910503045F,
    -0.1547454F,
    0.170227885F,
    -0.0398860537F,
    -0.0706718862F,
    0.173940316F,
    -0.150211096F,
    0.0669541731F,
};

// The same for units that the user approved later. Played by commit 40dffd1, before their
// parts could be changed.

template <>
constexpr Approved approved<ModernHighGainAmpUnit>{
    -0.0544778369F,
    -0.0731556788F,
    0.127038717F,
    -0.0927743539F,
    0.0513608083F,
    0.129046157F,
    -0.109773919F,
    0.103187628F,
    -0.0498961546F,
    -0.0697400197F,
    0.128879845F,
    -0.0917288139F,
    0.051994931F,
    0.129412845F,
    -0.10953331F,
    0.103337638F,
};

template <>
constexpr Approved approved<HardClipDistortionUnit>{
    0.000327928399F,
    -0.0627450719F,
    0.063431792F,
    -0.0419284925F,
    -0.0328645594F,
    0.0627592951F,
    -0.0633347109F,
    0.0543312468F,
    0.00195841724F,
    -0.0627790242F,
    0.0634149835F,
    -0.0419425555F,
    -0.0328691863F,
    0.0627586842F,
    -0.063334927F,
    0.0543309823F,
};

} // namespace

TEMPLATE_TEST_CASE(
    "Normal quality sounds exactly as approved",
    "[engine][quality]",
    SparklingCleanAmpUnit,
    ModernHighGainAmpUnit,
    MidPushOverdriveUnit,
    HardClipDistortionUnit
) {
    TestType unit;
    unit.prepare(spec);
    auto audio = twoNotes(4800);

    playInBlocks(unit, audio);

    for (std::size_t i = 0; i < approved<TestType>.size(); ++i) {
        CAPTURE(i);
        // Only allows for compilers that round differently.
        CHECK_THAT(audio.channel(0)[300 * i + 299], WithinAbs(approved<TestType>[i], 1e-6));
    }
}

TEMPLATE_TEST_CASE(
    "Each quality aliases much less than the one below",
    "[engine][quality]",
    SparklingCleanAmpUnit,
    MidPushOverdriveUnit,
    HardClipDistortionUnit,
    RoundFuzzUnit,
    ModernHighGainAmpUnit,
    CustomAmpUnit
) {
    constexpr Tone highNote{.frequency = 4186.0, .amplitude = 0.25};

    const double eco = aliasAt<TestType>(Quality::eco, highNote);
    const double normal = aliasAt<TestType>(Quality::normal, highNote);
    const double high = aliasAt<TestType>(Quality::high, highNote);

    CAPTURE(eco, normal, high);
    CHECK(normal < eco - 10.0);
    CHECK(high < normal - 10.0);
}

TEMPLATE_TEST_CASE(
    "Every quality has almost the same tone and level",
    "[engine][quality]",
    SparklingCleanAmpUnit,
    MidPushOverdriveUnit,
    HardClipDistortionUnit,
    RoundFuzzUnit,
    ModernHighGainAmpUnit,
    CustomAmpUnit
) {
    const auto quality = GENERATE(Quality::eco, Quality::high);
    const double frequency = GENERATE(100.0, 1000.0, 5000.0, 10000.0);
    CAPTURE(static_cast<int>(quality), frequency);
    const Tone tone{.frequency = frequency, .amplitude = 0.01};

    const double normal =
        amplitudeAt(playAt<TestType>(Quality::normal, tone), frequency, sampleRate);
    const double other = amplitudeAt(playAt<TestType>(quality, tone), frequency, sampleRate);

    // Eco is 0.45 dB darker at 10 kHz, because its filters are less exact there.
    CHECK_THAT(decibels(other / normal), WithinAbs(0.0, 0.5));
}

TEMPLATE_TEST_CASE(
    "A note keeps its level while the quality changes",
    "[engine][quality]",
    SparklingCleanAmpUnit,
    MidPushOverdriveUnit,
    HardClipDistortionUnit,
    RoundFuzzUnit,
    ModernHighGainAmpUnit,
    CustomAmpUnit
) {
    const auto quality = GENERATE(Quality::eco, Quality::high);
    CAPTURE(static_cast<int>(quality));
    constexpr double seconds = 1.0;
    constexpr double changeAt = 0.5;
    TestAudio audio{1, static_cast<int>(sampleRate * seconds)};
    audio.fillWithSine(1000.0F, 0.2F, sampleRate);
    TestAudio unchanged{1, static_cast<int>(sampleRate * seconds)};
    unchanged.fillWithSine(1000.0F, 0.2F, sampleRate);
    TestType unit;
    unit.prepare(spec);
    TestType reference;
    reference.prepare(spec);

    playInBlocks(unit, audio, [&](int start) {
        unit.setQuality(
            start < static_cast<int>(sampleRate * changeAt) ? Quality::normal : quality
        );
    });
    playInBlocks(reference, unchanged);

    constexpr int numParts = 50;
    constexpr double partSeconds = (seconds - changeAt) / numParts;
    for (int part = 0; part < numParts; ++part) {
        CAPTURE(part);
        const double start = changeAt + part * partSeconds;
        const double level =
            rmsDb(section(audio.channel(0), start, start + partSeconds, sampleRate));
        const double before =
            rmsDb(section(unchanged.channel(0), start, start + partSeconds, sampleRate));
        CHECK_THAT(level - before, WithinAbs(0.0, 0.1));
    }
}

TEMPLATE_TEST_CASE(
    "Knobs keep their positions when the quality changes",
    "[engine][quality]",
    SparklingCleanAmpUnit,
    MidPushOverdriveUnit,
    HardClipDistortionUnit,
    RoundFuzzUnit,
    ModernHighGainAmpUnit,
    CustomAmpUnit
) {
    const auto parameters = TestType::staticDescription().parameters;
    const auto turnAllKnobs = [&parameters](TestType& unit) {
        for (std::size_t i = 0; i < parameters.size(); ++i) {
            unit.setParameter(static_cast<int>(i), 8.0F);
        }
    };
    constexpr Tone tone{.frequency = 440.0, .amplitude = 0.05};
    TestType expected;
    expected.prepare(spec);
    expected.setQuality(Quality::high);
    turnAllKnobs(expected);
    TestType changed;
    changed.prepare(spec);
    turnAllKnobs(changed);
    static_cast<void>(playTone(changed, tone));

    changed.setQuality(Quality::high);

    const double level = rootMeanSquare(playTone(changed, tone));
    CHECK_THAT(decibels(level / rootMeanSquare(playTone(expected, tone))), WithinAbs(0.0, 0.01));
}

TEST_CASE("Each quality of the clean boost aliases less at its limit", "[engine][quality]") {
    constexpr Tone highNote{.frequency = 4186.0, .amplitude = 1.0};
    const auto alias = [&highNote](Quality quality) {
        CleanBoostUnit unit;
        unit.prepare(spec);
        unit.setParameter(CleanBoostUnit::boost, 20.0F);
        unit.setQuality(quality);
        return aliasDb(playTone(unit, highNote), highNote.frequency);
    };

    const double eco = alias(Quality::eco);
    const double normal = alias(Quality::normal);
    const double high = alias(Quality::high);

    CAPTURE(eco, normal, high);
    CHECK(normal < eco - 10.0);
    CHECK(high < normal - 10.0);
}

TEST_CASE("QualityFade finishes a change before it begins the next", "[engine][quality]") {
    QualityFade fade;
    fade.prepare(sampleRate);
    static_cast<void>(fade.advance());

    CHECK(fade.start(Quality::eco));
    CHECK(fade.playing() == Quality::normal);
    CHECK_FALSE(fade.start(Quality::high));
    double share = 0.0;
    while (fade.playing() != fade.coming()) {
        const double next = fade.advance();
        CHECK(next >= share);
        share = next;
    }

    CHECK(share == 1.0);
    CHECK(fade.playing() == Quality::eco);
    CHECK(fade.start(Quality::high));
}

TEST_CASE("QualityFade changes at once when there is no sound yet", "[engine][quality]") {
    QualityFade fade;
    fade.prepare(sampleRate);

    CHECK_FALSE(fade.start(Quality::high));
    CHECK(fade.playing() == Quality::high);

    static_cast<void>(fade.advance());
    CHECK(fade.start(Quality::eco));
    fade.reset();
    CHECK(fade.playing() == Quality::eco);
    CHECK(fade.coming() == Quality::eco);
}
