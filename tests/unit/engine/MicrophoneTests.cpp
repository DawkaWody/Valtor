// The movable microphones, tested through the cabinet that has them.

#include "engine/cab/ImpulseResponse.h"
#include "engine/cab/MicrophoneParameters.h"
#include "engine/dsp/Biquad.h"
#include "engine/units/cabinet/OpenBackCabinetUnit.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/FrequencyResponse.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TestAudio.h"
#include "tests/support/UnitPlayback.h"
#include "tests/support/WavBuilder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <random>
#include <vector>

using Catch::Matchers::WithinAbs;
using valtor::engine::Biquad;
using valtor::engine::BiquadCoefficients;
using valtor::engine::OpenBackCabinetUnit;
using namespace valtor::tests;

namespace {

using Control = OpenBackCabinetUnit::MicrophoneControl;

constexpr double sessionRate = 48000.0;
constexpr int responseLength = 8192;
constexpr float ribbon = 1.0F;

struct Setting {
    int index;
    float value;
};

constexpr int first(Control control) {
    return OpenBackCabinetUnit::microphoneParameter(0, control);
}

constexpr int second(Control control) {
    return OpenBackCabinetUnit::microphoneParameter(1, control);
}

void apply(OpenBackCabinetUnit& unit, const std::vector<Setting>& settings) {
    for (const auto& [index, value] : settings) {
        unit.setParameter(index, value);
    }
}

void prepare(OpenBackCabinetUnit& unit, int numChannels, double sampleRate = sessionRate) {
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = responseLength, .numChannels = numChannels}
    );
}

/// What a click sounds like through a cabinet with these settings.
TestAudio
responseWith(const std::vector<Setting>& settings, int numChannels, double rate = sessionRate) {
    OpenBackCabinetUnit unit;
    prepare(unit, numChannels, rate);
    apply(unit, settings);
    unit.reset();
    TestAudio audio{numChannels, responseLength};
    for (int i = 0; i < numChannels; ++i) {
        audio.channel(i).front() = 1.0F;
    }
    unit.process(audio.block());
    return audio;
}

std::vector<float> monoResponse(const std::vector<Setting>& settings) {
    return responseWith(settings, 1).channel(0);
}

double levelAt(const std::vector<float>& response, double frequency) {
    return responseDb(response, frequency, sessionRate);
}

/// The level of one frequency compared with another, which leaves out loudness.
double tilt(const std::vector<Setting>& settings, double frequency, double reference) {
    const auto response = monoResponse(settings);
    return levelAt(response, frequency) - levelAt(response, reference);
}

double energyOfDifference(const std::vector<float>& a, const std::vector<float>& b) {
    double sum = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const double difference = static_cast<double>(a[i]) - static_cast<double>(b[i]);
        sum += difference * difference;
    }
    return sum;
}

/// The cabinet exactly as the user approved it after listening, before it had
/// movable microphones. Never change this to make a test pass.
std::vector<float> approvedResponse(double sampleRate) {
    using Shape = BiquadCoefficients;
    constexpr double rate = 96000.0;
    constexpr double flatQ = std::numbers::sqrt2 / 2.0;
    const std::array shapes{
        Shape::highPass(rate, 82.0, 0.9),
        Shape::highPass(rate, 50.0, flatQ),
        Shape::peak(rate, 102.0, 1.6, 4.0),
        Shape::peak(rate, 430.0, 0.8, -4.0),
        Shape::peak(rate, 2700.0, 1.1, 5.0),
        Shape::peak(rate, 3700.0, 2.2, 3.0),
        Shape::peak(rate, 1250.0, 4.0, -2.0),
        Shape::peak(rate, 1750.0, 5.0, 1.5),
        Shape::peak(rate, 3150.0, 7.0, -2.0),
        Shape::peak(rate, 4500.0, 6.0, -3.0),
        Shape::peak(rate, 5900.0, 5.0, 3.0),
        Shape::lowPass(rate, 5200.0, 0.52),
        Shape::lowPass(rate, 5200.0, flatQ),
        Shape::lowPass(rate, 5200.0, 1.93),
    };
    std::vector<float> samples(5120);
    samples[0] = 1.0F;
    samples[28] = 0.16F;
    for (const auto& shape : shapes) {
        Biquad filter;
        filter.setCoefficients(shape);
        for (float& sample : samples) {
            sample = static_cast<float>(filter.process(sample));
        }
    }
    auto response = valtor::engine::makeImpulseResponse(samples, rate, sampleRate).value();
    response.resize(responseLength);
    // The cabinet's cuts at their default settings.
    Biquad lowCut;
    Biquad highCut;
    lowCut.setCoefficients(Shape::highPass(sampleRate, 20.0, flatQ));
    highCut.setCoefficients(Shape::lowPass(sampleRate, 20000.0, flatQ));
    for (float& sample : response) {
        sample = static_cast<float>(highCut.process(lowCut.process(sample)));
    }
    return response;
}

} // namespace

TEST_CASE("Default microphones sound like the approved cabinet", "[engine][units][microphones]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    CAPTURE(sampleRate);
    const auto approved = approvedResponse(sampleRate);

    auto audio = responseWith({}, 2, sampleRate);

    const double energy = energyOfDifference(approved, std::vector<float>(approved.size()));
    // The remaining difference is more than 60 dB below the sound itself.
    CHECK(energyOfDifference(audio.channel(0), approved) < 1e-6 * energy);
    CHECK(energyOfDifference(audio.channel(1), approved) < 1e-6 * energy);
}

TEST_CASE("The approved cabinet's levels haven't moved", "[engine][units][microphones]") {
    // Written down from the version that was listened to, at 48 kHz.
    const auto [frequency, level] = GENERATE(
        table<double, double>(
            {{50.0, -11.330},
             {82.0, 0.156},
             {110.0, 2.909},
             {220.0, -1.687},
             {440.0, -4.796},
             {880.0, -3.187},
             {1250.0, -4.386},
             {1760.0, 0.071},
             {2700.0, 3.855},
             {3500.0, 4.839},
             {4500.0, -2.161},
             {6000.0, -6.068},
             {8000.0, -25.007}}
        )
    );
    CAPTURE(frequency);

    CHECK_THAT(levelAt(monoResponse({}), frequency), WithinAbs(level, 0.03));
}

TEST_CASE("Microphone parameters are where their ids say", "[engine][units][microphones]") {
    const auto parameters = OpenBackCabinetUnit::staticDescription().parameters;
    const auto idAt = [&](int index) { return parameters[static_cast<std::size_t>(index)].id; };

    for (int i = 0; i < 2; ++i) {
        const auto& ids =
            valtor::engine::microphone_ids::microphones.at(static_cast<std::size_t>(i));
        const auto at = [&](Control control) {
            return idAt(OpenBackCabinetUnit::microphoneParameter(i, control));
        };
        CHECK(at(Control::on) == ids.on);
        CHECK(at(Control::kind) == ids.kind);
        CHECK(at(Control::position) == ids.position);
        CHECK(at(Control::distance) == ids.distance);
        CHECK(at(Control::level) == ids.level);
        CHECK(at(Control::pan) == ids.pan);
        CHECK(at(Control::polarity) == ids.polarity);
    }
    CHECK(idAt(OpenBackCabinetUnit::linedUp) == valtor::engine::microphone_ids::linedUp);
    CHECK(idAt(OpenBackCabinetUnit::lowCut) == "lowCut");
    CHECK(idAt(OpenBackCabinetUnit::highCut) == "highCut");
    CHECK(idAt(OpenBackCabinetUnit::level) == "level");
}

TEST_CASE("A microphone at the edge of the cone sounds darker", "[engine][units][microphones]") {
    const double centre = tilt({{first(Control::position), 0.0F}}, 3000.0, 400.0);
    const double middle = tilt({}, 3000.0, 400.0);
    const double edge = tilt({{first(Control::position), 100.0F}}, 3000.0, 400.0);

    CHECK(edge < middle - 3.0);
    CHECK(edge < centre - 3.0);
}

TEST_CASE("A distant microphone picks up less bass", "[engine][units][microphones]") {
    const double close = tilt({{first(Control::distance), 2.5F}}, 82.0, 800.0);
    const double distant = tilt({{first(Control::distance), 30.0F}}, 82.0, 800.0);

    CHECK(distant < close - 4.0);
}

TEST_CASE("Kinds of microphone differ as expected", "[engine][units][microphones]") {
    const std::vector<Setting> ribbonOn{{first(Control::kind), ribbon}};
    const std::vector<Setting> condenserOn{{first(Control::kind), 2.0F}};

    // A ribbon has more bass and less treble, a condenser has more air.
    CHECK(tilt(ribbonOn, 100.0, 800.0) > tilt({}, 100.0, 800.0) + 3.0);
    CHECK(tilt(ribbonOn, 3500.0, 800.0) < tilt({}, 3500.0, 800.0) - 3.0);
    CHECK(tilt(condenserOn, 7000.0, 3000.0) > tilt({}, 7000.0, 3000.0) + 3.0);
}

TEST_CASE("Moving a microphone doesn't change the loudness", "[engine][units][microphones]") {
    const float position = GENERATE(0.0F, 100.0F);
    const float distance = GENERATE(1.0F, 30.0F);
    const float kind = GENERATE(0.0F, 1.0F, 2.0F);
    CAPTURE(position, distance, kind);

    const auto response = monoResponse(
        {{first(Control::position), position},
         {first(Control::distance), distance},
         {first(Control::kind), kind}}
    );

    const auto powers = valtor::engine::loudnessSpectrum(response, sessionRate);
    double sum = 0.0;
    for (const double power : powers) {
        sum += power;
    }
    CHECK_THAT(10.0 * std::log10(sum / static_cast<double>(powers.size())), WithinAbs(0.0, 0.1));
}

TEST_CASE("The more distant microphone hears the speaker later", "[engine][units][microphones]") {
    // Only the second microphone is audible on the right.
    std::vector<Setting> settings{
        {first(Control::pan), -100.0F},
        {second(Control::on), 1.0F},
        {second(Control::pan), 100.0F},
        {second(Control::distance), 30.0F},
    };
    const auto peakPosition = [&](int channel) {
        auto audio = responseWith(settings, 2);
        const auto& samples = audio.channel(channel);
        const auto peak =
            std::ranges::max_element(samples, {}, [](float sample) { return std::abs(sample); });
        return static_cast<int>(peak - samples.begin());
    };
    // 27.5 cm take 0.80 ms, or 38 samples.
    constexpr int expectedDelay = 38;
    settings.push_back({OpenBackCabinetUnit::linedUp, 1.0F});
    const int linedUp = peakPosition(1);
    const int linedUpNear = peakPosition(0);
    settings.back().value = 0.0F;

    CHECK(std::abs(peakPosition(1) - linedUp - expectedDelay) <= 1);
    CHECK(peakPosition(0) == linedUpNear);
}

TEST_CASE("A single distant microphone adds no delay", "[engine][units][microphones]") {
    const auto close = monoResponse({{first(Control::distance), 1.0F}});
    const auto distant =
        monoResponse({{first(Control::distance), 30.0F}, {second(Control::distance), 1.0F}});
    const auto start = [](const std::vector<float>& samples) {
        return std::ranges::find_if(
                   samples, [](float sample) { return std::abs(sample) > 1e-3F; }
               ) -
               samples.begin();
    };

    CHECK(start(distant) == start(close));
}

TEST_CASE("Opposite polarity cancels two equal microphones", "[engine][units][microphones]") {
    const std::vector<Setting> same{
        {second(Control::on), 1.0F},
        {second(Control::kind), 0.0F},
        {second(Control::position), 40.0F},
    };
    auto opposite = same;
    opposite.push_back({second(Control::polarity), 1.0F});

    const auto single = monoResponse({});
    const auto doubled = monoResponse(same);
    const auto cancelled = monoResponse(opposite);

    CHECK_THAT(levelAt(doubled, 400.0) - levelAt(single, 400.0), WithinAbs(6.02, 0.01));
    CHECK(std::ranges::all_of(cancelled, [](float sample) { return std::abs(sample) < 1e-6F; }));
}

TEST_CASE("Panning places a microphone between the speakers", "[engine][units][microphones]") {
    auto audio = responseWith({{first(Control::pan), -100.0F}}, 2);
    const auto centre = monoResponse({});

    CHECK_THAT(levelAt(audio.channel(0), 400.0) - levelAt(centre, 400.0), WithinAbs(3.01, 0.01));
    CHECK(std::ranges::all_of(audio.channel(1), [](float sample) {
        return std::abs(sample) < 1e-6F;
    }));
}

TEST_CASE("Microphones move without clicks or allocations", "[engine][units][microphones]") {
    const auto parameters = OpenBackCabinetUnit::staticDescription().parameters;
    const int index = GENERATE(range(3, 18));
    const auto& range = parameters[static_cast<std::size_t>(index)];
    CAPTURE(range.id);
    OpenBackCabinetUnit unit;
    prepare(unit, 2);
    unit.setParameter(second(Control::on), 1.0F);
    unit.setParameter(second(Control::distance), 20.0F);
    unit.reset();
    TestAudio audio{2, 48000};
    audio.fillWithSine(110.0F, 0.5F, sessionRate);
    int allocations = 0;

    {
        const AllocationGuard guard;
        playInBlocks(unit, audio, [&](int start) {
            // Jumps between the ends, far faster than a hand can move.
            const bool isMaximum = start / 4800 % 2 == 1;
            unit.setParameter(index, isMaximum ? range.maximum : range.minimum);
        });
        allocations = guard.allocationCount();
    }

    CHECK(allocations == 0);
    // More than 58 dB below the note, though the settings jump at full range.
    CHECK(peakAbove(audio.channel(0), 3000.0, sessionRate) < 6e-4F);
    CHECK(peakAbove(audio.channel(1), 3000.0, sessionRate) < 6e-4F);
}

TEST_CASE("Block size doesn't change moving microphones", "[engine][units][microphones]") {
    const int blockSize = GENERATE(1, 7, 100, 480);
    CAPTURE(blockSize);
    const auto play = [](int size) {
        OpenBackCabinetUnit unit;
        prepare(unit, 1);
        TestAudio audio{1, 4800};
        audio.fillWithSine(110.0F, 0.5F, sessionRate);
        unit.setParameter(first(Control::position), 100.0F);
        for (int start = 0; start < 4800; start += size) {
            const std::array pointers{audio.channel(0).data() + start};
            unit.process({pointers.data(), 1, std::min(size, 4800 - start)});
        }
        return audio.channel(0);
    };

    CHECK(play(blockSize) == play(4800));
}

TEST_CASE("The cabinet treats both channels alike", "[engine][units][microphones]") {
    constexpr int length = 24000;
    std::mt19937 random{1}; // NOLINT(cert-msc51-cpp): the same sound every time.
    std::uniform_real_distribution<float> noise{-0.5F, 0.5F};
    TestAudio both{2, length};
    TestAudio rightOnly{2, length};
    for (std::size_t i = 0; i < length; ++i) {
        const float right = noise(random);
        // The channels are the same at first, then different, then the same again.
        const bool isDifferent = i > 8000 && i < 14000;
        both.channel(0)[i] = isDifferent ? noise(random) : right;
        both.channel(1)[i] = right;
        rightOnly.channel(1)[i] = right;
    }
    OpenBackCabinetUnit saving;
    OpenBackCabinetUnit calculating;
    prepare(saving, 2);
    prepare(calculating, 2);

    playInBlocks(saving, both);
    playInBlocks(calculating, rightOnly);

    CHECK(both.channel(1) == rightOnly.channel(1));
}

TEST_CASE("A user's response has no movable microphones", "[engine][units][microphones]") {
    const TemporaryFolder folder;
    const auto file = folder.path() / "response.wav";
    WavBuilder{}.format({}).floatData(std::array{0.0F, -0.5F, 0.2F}).writeTo(file);
    const auto play = [&](float position) {
        OpenBackCabinetUnit unit;
        REQUIRE(unit.loadFile(file));
        prepare(unit, 1);
        unit.setParameter(first(Control::position), position);
        unit.setParameter(first(Control::on), 0.0F);
        unit.setParameter(second(Control::on), 1.0F);
        unit.reset();
        TestAudio audio{1, 64};
        audio.channel(0).front() = 1.0F;
        unit.process(audio.block());
        return audio.channel(0);
    };

    const auto response = play(100.0F);

    CHECK(response == play(0.0F));
    CHECK(response.front() < -0.5F);
}
