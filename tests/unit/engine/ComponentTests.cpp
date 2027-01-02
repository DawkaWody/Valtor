// Parts that the user can change, in every unit that has them.

#include "engine/units/UnitRegistry.h"
#include "engine/units/amp/CustomAmpUnit.h"
#include "engine/units/cabinet/OpenBackCabinetUnit.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/PluckedStrings.h"
#include "tests/support/ToneAnalysis.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace valtor::engine;
using namespace valtor::tests;

namespace {

constexpr double sampleRate = 48000.0;
constexpr ProcessSpec spec{
    .sampleRate = sampleRate, .maximumBlockSize = playbackBlockSize, .numChannels = 1
};

/// A component of a unit, and optionally the preamp that a custom amp has meanwhile.
struct Component {
    std::string unitId;
    int index = 0;
    int preamp = -1;

    [[nodiscard]] std::unique_ptr<Unit> makeUnit() const {
        auto unit = createUnit(unitId);
        if (preamp >= 0) {
            unit->setParameter(CustomAmpUnit::preamp, static_cast<float>(preamp));
        }
        return unit;
    }

    [[nodiscard]] const ParameterDescription& description() const {
        for (const auto* unit : allUnitDescriptions()) {
            if (unit->id == unitId) {
                return unit->parameters[static_cast<std::size_t>(index)];
            }
        }
        throw std::logic_error{"There is no such unit."};
    }

    /// The choices of a list, or both ends and the middle of a knob.
    [[nodiscard]] std::vector<float> values() const {
        const auto& parameter = description();
        if (parameter.choices.empty()) {
            return {parameter.minimum, parameter.defaultValue, parameter.maximum};
        }
        std::vector<float> result;
        result.reserve(parameter.choices.size());
        for (std::size_t i = 0; i < parameter.choices.size(); ++i) {
            result.push_back(static_cast<float>(i));
        }
        return result;
    }
};

/// Every component, for the custom amp once with each preamp.
std::vector<Component> allComponents() {
    std::vector<Component> result;
    for (const auto* unit : allUnitDescriptions()) {
        const bool isCustom = unit->id == CustomAmpUnit::staticDescription().id;
        for (std::size_t i = 0; i < unit->parameters.size(); ++i) {
            if (unit->parameters[i].group != ParameterGroup::components) {
                continue;
            }
            const int index = static_cast<int>(i);
            if (!isCustom || index == CustomAmpUnit::preamp) {
                result.push_back({.unitId = std::string{unit->id}, .index = index});
                continue;
            }
            for (int preamp = 0; preamp < static_cast<int>(numPreampKinds); ++preamp) {
                result.push_back(
                    {.unitId = std::string{unit->id}, .index = index, .preamp = preamp}
                );
            }
        }
    }
    return result;
}

Component nextComponent() {
    static const auto components = allComponents();
    const auto position = GENERATE_COPY(range(std::size_t{0}, components.size()));
    return components[position];
}

enum class Loudness { usual, gentlyPlayed, turnedUp };

/// Much gain and the highest master. Only then do all power amps work hard enough to show
/// their character, as in real amps.
void turnUp(Unit& unit) {
    const auto parameters = unit.description().parameters;
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        const auto id = parameters[i].id;
        if (id == "gain" || id == "volume") {
            unit.setParameter(static_cast<int>(i), 0.8F * parameters[i].maximum);
        } else if (id == "master") {
            unit.setParameter(static_cast<int>(i), parameters[i].maximum);
        }
    }
}

/// Plays a second of plucked strings with one value of a component, amps through a
/// cabinet.
std::vector<float> playStrings(const Component& component, float value, Loudness volume) {
    const auto unit = component.makeUnit();
    unit->setParameter(component.index, value);
    if (volume == Loudness::turnedUp) {
        turnUp(*unit);
    }
    unit->prepare(spec);
    TestAudio audio{1, static_cast<int>(sampleRate)};
    std::copy_n(pluckedStrings().begin(), audio.channel(0).size(), audio.channel(0).begin());
    if (volume == Loudness::gentlyPlayed) {
        for (float& sample : audio.channel(0)) {
            sample *= 0.1F;
        }
    }
    playInBlocks(*unit, audio);
    if (unit->description().category == UnitCategory::amp) {
        OpenBackCabinetUnit cabinet;
        cabinet.prepare(spec);
        playInBlocks(cabinet, audio);
    }
    return audio.channel(0);
}

/// The level in octave bands from 60 Hz to 8 kHz.
std::vector<double> octaveLevelsDb(const std::vector<float>& samples) {
    std::vector<double> levels;
    for (const double frequency : {62.5, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0}) {
        Biquad below;
        Biquad above;
        below.setCoefficients(
            BiquadCoefficients::highPass(sampleRate, frequency / std::numbers::sqrt2, 0.7)
        );
        above.setCoefficients(
            BiquadCoefficients::highPass(sampleRate, frequency * std::numbers::sqrt2, 0.7)
        );
        std::vector<float> band;
        band.reserve(samples.size());
        for (const float sample : samples) {
            const double upper = below.process(sample);
            band.push_back(static_cast<float>(upper - above.process(upper)));
        }
        levels.push_back(rmsDb(band));
    }
    return levels;
}

double largestDifference(const std::vector<double>& a, const std::vector<double>& b) {
    double largest = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        largest = std::max(largest, std::abs(a[i] - b[i]));
    }
    return largest;
}

} // namespace

TEST_CASE("Every component changes the tone", "[engine][components][slow]") {
    const auto component = nextComponent();
    CAPTURE(component.unitId, component.description().id, component.preamp);
    const bool isKnob = component.description().choices.empty();
    const auto values = component.values();
    // The octaves of both ways to play in a row. Parts differ in how they distort, so quiet
    // notes change most once loud ones are about as loud as before.
    std::vector<std::vector<double>> sounds;
    for (const float value : values) {
        auto sound = octaveLevelsDb(playStrings(component, value, Loudness::gentlyPlayed));
        const auto turnedUp = octaveLevelsDb(playStrings(component, value, Loudness::turnedUp));
        sound.insert(sound.end(), turnedUp.begin(), turnedUp.end());
        sounds.push_back(std::move(sound));
    }

    for (std::size_t i = 0; i < values.size(); ++i) {
        for (std::size_t other = i + 1; other < values.size(); ++other) {
            const bool areEnds = i == 0 && other + 1 == values.size();
            if (isKnob && !areEnds) {
                continue;
            }
            CAPTURE(values[i], values[other]);
            CHECK(largestDifference(sounds[i], sounds[other]) > 0.5);
        }
    }
}

TEST_CASE("Swapping a component hardly changes the level", "[engine][components][slow]") {
    const auto component = nextComponent();
    if (component.description().choices.empty()) {
        return; // Bias and sag are knobs that may change it.
    }
    CAPTURE(component.unitId, component.description().id, component.preamp);
    std::vector<double> levels;
    for (const float value : component.values()) {
        levels.push_back(loudnessDb(playStrings(component, value, Loudness::usual)));
    }
    CAPTURE(levels);

    const auto [quietest, loudest] = std::ranges::minmax(levels);

    CHECK(loudest - quietest < 3.0);
}

TEST_CASE("Components change while playing without clicks", "[engine][components][slow]") {
    const auto component = nextComponent();
    CAPTURE(component.unitId, component.description().id, component.preamp);
    const auto values = component.values();
    constexpr double secondsEach = 0.5;
    const int samplesEach = static_cast<int>(sampleRate * secondsEach);
    const int numChanges = static_cast<int>(values.size());
    // There and back to the first. So low that hardly any distortion reaches the range where
    // clicks are looked for.
    TestAudio audio{1, samplesEach * (numChanges + 1)};
    audio.fillWithSine(55.0F, 0.05F, sampleRate);
    const auto unit = component.makeUnit();
    unit->setParameter(component.index, values.front());
    unit->prepare(spec);
    int allocations = 0;

    {
        const AllocationGuard guard;
        playInBlocks(*unit, audio, [&](int start) {
            const auto part = static_cast<std::size_t>(start / samplesEach);
            unit->setParameter(component.index, values[part % values.size()]);
        });
        allocations = guard.allocationCount();
    }

    CHECK(allocations == 0);
    CHECK(audio.isFinite());
    for (int change = 1; change <= numChanges; ++change) {
        const double time = change * secondsEach;
        const auto part = [&audio](double start, double end) {
            return peakAbove(section(audio.channel(0), start, end, sampleRate), 5000.0, sampleRate);
        };
        const float steadyPeak = std::max(part(time - 0.2, time), part(time + 0.25, time + 0.49));
        CAPTURE(change, steadyPeak);
        CHECK(part(time - 0.03, time + 0.25) < std::max(1e-4F, 1.2F * steadyPeak));
    }
}

TEST_CASE("Components keep silence silent", "[engine][components]") {
    const auto component = nextComponent();
    CAPTURE(component.unitId, component.description().id, component.preamp);
    for (const float value : component.values()) {
        CAPTURE(value);
        const auto unit = component.makeUnit();
        unit->setParameter(component.index, value);
        unit->prepare(spec);
        TestAudio audio{1, 4800};

        playInBlocks(*unit, audio);

        CHECK(audio.peak() < 1e-6F);
    }
}

TEST_CASE("Amps built at random stay within bounds when pushed", "[engine][components][slow]") {
    std::mt19937 random{1}; // NOLINT(cert-msc51-cpp): the same amps every time.
    const auto parameters = CustomAmpUnit::staticDescription().parameters;
    constexpr int numAmps = 40;
    for (int amp = 0; amp < numAmps; ++amp) {
        CustomAmpUnit unit;
        unit.prepare(spec);
        unit.setQuality(allQualities.at(static_cast<std::size_t>(amp) % numQualities));
        std::string settings;
        for (std::size_t i = 0; i < parameters.size(); ++i) {
            // Mostly the ends, which are the hardest.
            std::uniform_int_distribution<int> step{0, 2};
            const float position = 0.5F * static_cast<float>(step(random));
            const float value = position * parameters[i].maximum;
            unit.setParameter(static_cast<int>(i), value);
            settings += std::string{parameters[i].id} + " " + std::to_string(value) + ", ";
        }
        CAPTURE(settings);
        TestAudio audio{1, static_cast<int>(sampleRate) / 2};
        audio.fillWithSine(82.4F, 4.0F, sampleRate); // Far above what an interface delivers.

        playInBlocks(unit, audio);

        CHECK(audio.isFinite());
        CHECK(audio.peak() < 10.0F);
    }
}

TEST_CASE("Several components can change at once and in quick succession", "[engine][components]") {
    CustomAmpUnit expected;
    expected.setParameter(CustomAmpUnit::powerTube, 3.0F);
    expected.setParameter(CustomAmpUnit::preamp, 2.0F);
    expected.prepare(spec);
    CustomAmpUnit unit;
    unit.prepare(spec);
    constexpr Tone tone{.frequency = 220.0, .amplitude = 0.1};
    TestAudio audio{1, playbackBlockSize};

    for (int i = 0; i < 20; ++i) { // All of them during the first change.
        unit.setParameter(CustomAmpUnit::powerTube, static_cast<float>(i % 5));
        unit.setParameter(CustomAmpUnit::preamp, static_cast<float>(i % 3));
        unit.process(audio.block());
    }
    unit.setParameter(CustomAmpUnit::powerTube, 3.0F);
    unit.setParameter(CustomAmpUnit::preamp, 2.0F);
    const double level = rootMeanSquare(playTone(unit, tone));

    CHECK(std::abs(decibels(level / rootMeanSquare(playTone(expected, tone)))) < 0.01);
}

TEST_CASE("Values between two components choose the nearest", "[engine][components]") {
    constexpr Tone tone{.frequency = 220.0, .amplitude = 0.1};
    const auto play = [&tone](float value) {
        CustomAmpUnit unit;
        unit.setParameter(CustomAmpUnit::powerTube, value);
        unit.prepare(spec);
        return playTone(unit, tone);
    };

    CHECK(play(2.4F) == play(2.0F));
    CHECK(play(2.6F) == play(3.0F));
}
