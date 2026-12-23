#include "engine/units/reverb/RoomReverbUnit.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <numbers>
#include <numeric>
#include <random>

using namespace valtor::engine;
using namespace valtor::tests;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

struct Settings {
    float size = 40.0F;
    float decaySeconds = 0.9F;
    float damping = 50.0F;
    float mix = 100.0F;
};

void prepare(RoomReverbUnit& unit, const Settings& settings, double sampleRate = 48000.0) {
    unit.setParameter(RoomReverbUnit::size, settings.size);
    unit.setParameter(RoomReverbUnit::decay, settings.decaySeconds);
    unit.setParameter(RoomReverbUnit::damping, settings.damping);
    unit.setParameter(RoomReverbUnit::mix, settings.mix);
    unit.prepare(
        {.sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 2}
    );
}

/// The reverb of a single click in the middle.
TestAudio playClick(const Settings& settings, double seconds, double sampleRate = 48000.0) {
    RoomReverbUnit unit;
    prepare(unit, settings, sampleRate);
    TestAudio audio{2, static_cast<int>(seconds * sampleRate)};
    audio.channel(0)[0] = 1.0F;
    audio.channel(1)[0] = 1.0F;
    playInBlocks(unit, audio);
    return audio;
}

/// Keeps about an octave around a frequency.
std::vector<float> octaveBand(std::vector<float> samples, double centre, double sampleRate) {
    std::array<Biquad, 4> filters;
    const double low = centre / std::numbers::sqrt2;
    const double high = centre * std::numbers::sqrt2;
    filters[0].setCoefficients(BiquadCoefficients::highPass(sampleRate, low, 0.7));
    filters[1].setCoefficients(BiquadCoefficients::highPass(sampleRate, low, 0.7));
    filters[2].setCoefficients(BiquadCoefficients::lowPass(sampleRate, high, 0.7));
    filters[3].setCoefficients(BiquadCoefficients::lowPass(sampleRate, high, 0.7));
    for (float& sample : samples) {
        double value = sample;
        for (auto& filter : filters) {
            value = filter.process(value);
        }
        sample = static_cast<float>(value);
    }
    return samples;
}

/// The time to fall by 60 dB, from the slope between -5 and -35 dB. Uses the
/// backward integration of M. R. Schroeder, "New Method of Measuring
/// Reverberation Time" (J. Acoust. Soc. Am. 37, 1965).
double measureDecaySeconds(const std::vector<float>& samples, double sampleRate) {
    std::vector<double> energyLeft(samples.size() + 1, 0.0);
    for (std::size_t i = samples.size(); i-- > 0;) {
        energyLeft[i] = energyLeft[i + 1] + static_cast<double>(samples[i]) * samples[i];
    }
    const auto timeAt = [&](double level) {
        const double energy = energyLeft.front() * std::pow(10.0, level / 10.0);
        const auto position =
            std::ranges::find_if(energyLeft, [energy](double value) { return value <= energy; });
        return static_cast<double>(position - energyLeft.begin()) / sampleRate;
    };
    return 2.0 * (timeAt(-35.0) - timeAt(-5.0));
}

/// The strength of one frequency in a faded window of sound.
double powerAt(std::span<const float> samples, double frequency, double sampleRate) {
    const double coefficient = 2.0 * std::cos(2.0 * std::numbers::pi * frequency / sampleRate);
    const double windowStep = 2.0 * std::numbers::pi / static_cast<double>(samples.size());
    double last = 0.0;
    double beforeLast = 0.0;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const double window = 0.5 - 0.5 * std::cos(windowStep * static_cast<double>(i));
        const double value = window * samples[i] + coefficient * last - beforeLast;
        beforeLast = last;
        last = value;
    }
    return last * last + beforeLast * beforeLast - coefficient * last * beforeLast;
}

TestAudio makeNoise(int numChannels, int numSamples) {
    TestAudio audio{numChannels, numSamples};
    // NOLINTNEXTLINE(bugprone-random-generator-seed): Tests must be repeatable.
    std::minstd_rand random{1};
    for (float& sample : audio.channel(0)) {
        sample = 0.2F * (static_cast<float>(random()) / static_cast<float>(random.max()) - 0.5F);
    }
    for (int channel = 1; channel < numChannels; ++channel) {
        audio.channel(channel) = audio.channel(0);
    }
    return audio;
}

} // namespace

TEST_CASE("RoomReverbUnit decays in the time shown on the knob", "[engine][units][slow]") {
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    const float size = GENERATE(0.0F, 100.0F);
    const float decaySeconds = GENERATE(0.5F, 2.0F);
    CAPTURE(sampleRate, size, decaySeconds);

    auto audio = playClick(
        {.size = size, .decaySeconds = decaySeconds, .damping = 0.0F},
        1.5 * decaySeconds,
        sampleRate
    );

    const auto middle = octaveBand(audio.channel(0), 500.0, sampleRate);
    CHECK_THAT(measureDecaySeconds(middle, sampleRate), WithinRel(decaySeconds, 0.1F));
}

TEST_CASE("RoomReverbUnit damping shortens only the treble", "[engine][units]") {
    constexpr double sampleRate = 48000.0;

    auto audio = playClick({.decaySeconds = 2.0F, .damping = 50.0F}, 3.0);

    const auto low = octaveBand(audio.channel(0), 250.0, sampleRate);
    const auto treble = octaveBand(audio.channel(0), 6000.0, sampleRate);
    CHECK_THAT(measureDecaySeconds(low, sampleRate), WithinRel(2.0, 0.1));
    CHECK(measureDecaySeconds(treble, sampleRate) < 1.0);
}

TEST_CASE("RoomReverbUnit spreads a mono signal in stereo", "[engine][units]") {
    auto audio = playClick({}, 1.0);

    double product = 0.0;
    double leftEnergy = 0.0;
    double rightEnergy = 0.0;
    for (std::size_t i = 0; i < audio.channel(0).size(); ++i) {
        const double left = audio.channel(0)[i];
        const double right = audio.channel(1)[i];
        product += left * right;
        leftEnergy += left * left;
        rightEnergy += right * right;
    }
    CHECK_THAT(product / std::sqrt(leftEnergy * rightEnergy), WithinAbs(0.0, 0.1));
    CHECK_THAT(10.0 * std::log10(leftEnergy / rightEnergy), WithinAbs(0.0, 1.0));
}

TEST_CASE("RoomReverbUnit has no single resonance that rings", "[engine][units][slow]") {
    constexpr double sampleRate = 48000.0;
    constexpr int numNeighbours = 60;
    const float size = GENERATE(0.0F, 40.0F, 100.0F);
    CAPTURE(size);

    auto audio = playClick({.size = size, .decaySeconds = 2.0F}, 1.0);

    // Compares each frequency with the average around it, late in the tail.
    std::vector<double> powers;
    for (int frequency = 150; frequency < 3000; frequency += 2) {
        const auto tail = section(audio.channel(0), 0.5, 0.8, sampleRate);
        powers.push_back(powerAt(tail, frequency, sampleRate));
    }
    double highestRatio = 0.0;
    for (auto centre = powers.begin() + numNeighbours; centre < powers.end() - numNeighbours;
         ++centre) {
        const double sum = std::accumulate(centre - numNeighbours, centre + numNeighbours, 0.0);
        highestRatio = std::max(highestRatio, *centre * 2.0 * numNeighbours / sum);
    }
    // Even pure noise reaches about 10 dB by chance.
    CHECK(10.0 * std::log10(highestRatio) < 15.0);
}

TEST_CASE("RoomReverbUnit ends in complete silence", "[engine][units]") {
    auto audio = playClick({.decaySeconds = 0.2F}, 2.0);

    CHECK(audio.channel(0).back() == 0.0F);
    CHECK(audio.channel(1).back() == 0.0F);
}

TEST_CASE("RoomReverbUnit is about as loud at any decay time", "[engine][units][slow]") {
    constexpr double sampleRate = 48000.0;
    const float decaySeconds = GENERATE(0.2F, 0.9F, 5.0F);
    CAPTURE(decaySeconds);
    RoomReverbUnit unit;
    prepare(unit, {.decaySeconds = decaySeconds});
    auto audio = makeNoise(2, 6 * 48000);
    const double before = rmsDb(section(audio.channel(0), 5.0, 6.0, sampleRate));

    playInBlocks(unit, audio);

    const double after = rmsDb(section(audio.channel(0), 5.0, 6.0, sampleRate));
    CHECK_THAT(after - before, WithinAbs(-4.0, 4.0));
}

TEST_CASE("RoomReverbUnit passes the dry sound unchanged at zero mix", "[engine][units]") {
    const int numChannels = GENERATE(1, 2);
    CAPTURE(numChannels);
    RoomReverbUnit unit;
    prepare(unit, {.mix = 0.0F});
    auto audio = makeNoise(numChannels, 48000);
    const auto original = audio.channel(0);

    playInBlocks(unit, audio);

    CHECK(audio.channel(0) == original);
    CHECK(audio.channel(numChannels - 1) == original);
}

TEST_CASE("RoomReverbUnit doesn't click when knobs move fast", "[engine][units]") {
    constexpr double sampleRate = 48000.0;
    const int knob = GENERATE(
        static_cast<int>(RoomReverbUnit::size),
        static_cast<int>(RoomReverbUnit::decay),
        static_cast<int>(RoomReverbUnit::damping),
        static_cast<int>(RoomReverbUnit::mix)
    );
    CAPTURE(knob);
    RoomReverbUnit unit;
    prepare(unit, {});
    TestAudio audio{2, 2 * 48000};
    audio.fillWithSine(200.0F, 0.5F, sampleRate);
    for (std::size_t i = 0; i < 9600; ++i) {
        const float progress = static_cast<float>(i) / 9600.0F;
        const float gain = progress * progress * (3.0F - 2.0F * progress);
        audio.channel(0)[i] *= gain;
        audio.channel(1)[i] *= gain;
    }

    playInBlocks(unit, audio, [&unit, knob](int start) {
        const auto& range = unit.description().parameters[static_cast<std::size_t>(knob)];
        const float position = static_cast<float>((start / 64 * 7) % 40) / 40.0F;
        unit.setParameter(knob, std::lerp(range.minimum, range.maximum, position));
    });

    // Over 50 dB below the sine.
    CHECK(peakAbove(audio.channel(0), 2000.0, sampleRate) < 1.5e-3F);
}

TEST_CASE("RoomReverbUnit stays bounded while the size keeps moving", "[engine][units][slow]") {
    RoomReverbUnit unit;
    prepare(unit, {.decaySeconds = 5.0F, .damping = 0.0F});
    auto audio = makeNoise(2, 10 * 48000);

    playInBlocks(unit, audio, [&unit](int start) {
        unit.setParameter(RoomReverbUnit::size, (start / 1600) % 2 == 0 ? 0.0F : 100.0F);
    });

    CHECK(audio.peak() < 1.0F);
}
