// Rules that every unit must follow. New units are covered automatically once
// they are listed in the unit registry. The mix of a path isn't listed there,
// because it can't be added by hand, but follows the same rules.

#include "engine/units/UnitRegistry.h"
#include "engine/units/utility/PathMixUnit.h"
#include "tests/support/AllocationGuard.h"
#include "tests/support/TestAudio.h"
#include "tests/support/UnitPlayback.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <set>
#include <string>

using namespace valtor::engine;
using valtor::tests::AllocationGuard;
using valtor::tests::TestAudio;

namespace {

constexpr int blockSize = 128;
constexpr int numBlocks = 50;

std::unique_ptr<Unit> nextUnit() {
    const auto factories = allUnitFactories();
    const auto index = GENERATE_COPY(range(std::size_t{0}, factories.size() + 1));
    return index < factories.size() ? factories[index]() : std::make_unique<PathMixUnit>(0);
}

void setAllParameters(Unit& unit, float ParameterDescription::* value) {
    const auto parameters = unit.description().parameters;
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        unit.setParameter(static_cast<int>(i), parameters[i].*value);
    }
}

} // namespace

TEST_CASE("Every unit has a complete description", "[engine][units][contract]") {
    const auto unit = nextUnit();
    const auto& description = unit->description();
    CAPTURE(description.id);

    CHECK_FALSE(description.id.empty());
    CHECK_FALSE(description.name.empty());
    CHECK_FALSE(description.soundHint.empty());
    CHECK_FALSE(description.circuitHint.empty());
    CHECK_FALSE(description.tags.empty());

    std::set<std::string_view> parameterIds;
    for (const auto& parameter : description.parameters) {
        CAPTURE(parameter.id);
        CHECK_FALSE(parameter.name.empty());
        CHECK(parameter.minimum < parameter.maximum);
        CHECK(parameter.defaultValue >= parameter.minimum);
        CHECK(parameter.defaultValue <= parameter.maximum);
        CHECK(parameterIds.insert(parameter.id).second);
    }
}

TEST_CASE("Unit ids are unique", "[engine][units][contract]") {
    std::set<std::string> ids;
    for (const auto factory : allUnitFactories()) {
        const std::string id{factory()->description().id};
        CAPTURE(id);
        CHECK(ids.insert(id).second);
    }
}

TEST_CASE("Every unit stays silent when it receives silence", "[engine][units][contract]") {
    const auto unit = nextUnit();
    CAPTURE(unit->description().id);
    unit->prepare({.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 2});
    TestAudio audio{2, blockSize};
    float peak = 0.0F;

    for (int i = 0; i < numBlocks; ++i) {
        audio.fill(0.0F); // Otherwise an amp would amplify its own output again and again.
        unit->process(audio.block());
        peak = std::max(peak, audio.peak());
    }

    CHECK(peak < 1e-6F);
}

TEST_CASE("Every unit survives extreme settings without allocating", "[engine][units][contract]") {
    const auto unit = nextUnit();
    const double sampleRate = GENERATE(44100.0, 48000.0, 96000.0);
    CAPTURE(unit->description().id, sampleRate);
    unit->prepare({.sampleRate = sampleRate, .maximumBlockSize = blockSize, .numChannels = 2});
    TestAudio audio{2, blockSize};
    bool isFinite = true;
    int allocations = 0;

    for (int i = 0; i < numBlocks; ++i) {
        audio.fillWithSine(110.0F, 1.0F, sampleRate);
        {
            const AllocationGuard guard;
            const bool useMinimum = i % 2 == 0;
            setAllParameters(
                *unit, useMinimum ? &ParameterDescription::minimum : &ParameterDescription::maximum
            );
            unit->process(audio.block());
            allocations += guard.allocationCount();
        }
        isFinite = isFinite && audio.isFinite();
    }

    CHECK(isFinite);
    CHECK(allocations == 0);
}

TEST_CASE("Every unit changes its quality without clicks", "[engine][units][contract][slow]") {
    const auto unit = nextUnit();
    const auto from = GENERATE(Quality::eco, Quality::normal, Quality::high);
    const auto to = GENERATE(Quality::eco, Quality::normal, Quality::high);
    CAPTURE(unit->description().id, static_cast<int>(from), static_cast<int>(to));
    constexpr double sampleRate = 48000.0;
    constexpr double seconds = 1.0;
    // So low that most units don't distort it into the range where clicks are looked for.
    TestAudio audio{1, static_cast<int>(sampleRate * seconds)};
    audio.fillWithSine(55.0F, 0.1F, sampleRate);
    unit->prepare(
        {.sampleRate = sampleRate,
         .maximumBlockSize = valtor::tests::playbackBlockSize,
         .numChannels = 1}
    );
    int allocations = 0;

    {
        const AllocationGuard guard;
        valtor::tests::playInBlocks(*unit, audio, [&](int start) {
            unit->setQuality(start < static_cast<int>(sampleRate * 0.5) ? from : to);
        });
        allocations = guard.allocationCount();
    }

    // Heavy distortion reaches that range, so a click must stand out from it.
    const auto before = valtor::tests::section(audio.channel(0), 0.25, 0.49, sampleRate);
    const auto after = valtor::tests::section(audio.channel(0), 0.75, seconds, sampleRate);
    const float steadyPeak = std::max(
        valtor::tests::peakAbove(before, 5000.0, sampleRate),
        valtor::tests::peakAbove(after, 5000.0, sampleRate)
    );
    const auto changing = valtor::tests::section(audio.channel(0), 0.45, seconds, sampleRate);
    CHECK(allocations == 0);
    CHECK(audio.isFinite());
    CHECK(
        valtor::tests::peakAbove(changing, 5000.0, sampleRate) < std::max(1e-4F, 1.1F * steadyPeak)
    );
}

TEST_CASE("Every unit has the same delay in every quality", "[engine][units][contract]") {
    const auto unit = nextUnit();
    CAPTURE(unit->description().id);
    unit->prepare({.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 1});
    const int latency = unit->latencySamples();

    for (const auto quality : allQualities) {
        unit->setQuality(quality);
        CHECK(unit->latencySamples() == latency);
    }
}

TEST_CASE("Every unit prepared for stereo also plays mono", "[engine][units][contract]") {
    const auto unit = nextUnit();
    CAPTURE(unit->description().id);
    unit->prepare({.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 2});
    TestAudio audio{1, blockSize};
    audio.fillWithSine(110.0F, 0.5F, 48000.0);

    unit->process(audio.block());

    CHECK(audio.isFinite());
}

TEST_CASE("Every unit accepts blocks of any size up to the maximum", "[engine][units][contract]") {
    const auto unit = nextUnit();
    const int size = GENERATE(0, 1, 17, blockSize);
    CAPTURE(unit->description().id, size);
    unit->prepare({.sampleRate = 48000.0, .maximumBlockSize = blockSize, .numChannels = 1});
    TestAudio audio{1, size, 0.5F};

    unit->process(audio.block());

    CHECK(audio.isFinite());
}
