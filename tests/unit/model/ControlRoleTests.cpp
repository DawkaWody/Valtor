#include "engine/units/UnitRegistry.h"
#include "model/variations/ControlRole.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <stdexcept>

using namespace valtor::model;
using valtor::engine::ParameterDescription;
using valtor::engine::UnitCategory;
using valtor::engine::UnitDescription;

namespace {

/// The role of a knob of a unit that comes with Valtor.
ControlRole roleIn(std::string_view unitId, std::string_view knobId) {
    for (const auto* unit : valtor::engine::allUnitDescriptions()) {
        if (unit->id == unitId) {
            return roleOf(*unit, *std::ranges::find(unit->parameters, knobId, [](const auto& knob) {
                return knob.id;
            }));
        }
    }
    throw std::runtime_error{"No such unit"};
}

} // namespace

TEST_CASE("Variations leave levels and stereo places alone", "[model][variations]") {
    CHECK(roleIn("drive.midPushOverdrive", "level") == ControlRole::fixed);
    CHECK(roleIn("amp.sparklingClean", "master") == ControlRole::fixed);
    CHECK(roleIn("amp.neuralCapture", "inputLevel") == ControlRole::fixed);
    CHECK(roleIn("cabinet.openBack1x12", "microphone1Level") == ControlRole::fixed);
    CHECK(roleIn("cabinet.openBack1x12", "microphone1Pan") == ControlRole::fixed);
    CHECK(roleIn("cabinet.openBack1x12", "microphone1Polarity") == ControlRole::fixed);
}

TEST_CASE("Variations tell knobs by what they do", "[model][variations]") {
    CHECK(roleIn("amp.sparklingClean", "treble") == ControlRole::shaping);
    CHECK(roleIn("drive.midPushOverdrive", "drive") == ControlRole::shaping);
    CHECK(roleIn("amp.sparklingClean", "volume") == ControlRole::careful);
    CHECK(roleIn("delay.digital", "feedback") == ControlRole::careful);
    CHECK(roleIn("delay.digital", "time") == ControlRole::echoTime);
    CHECK(roleIn("cabinet.openBack1x12", "microphone1Type") == ControlRole::choice);
    CHECK(roleIn("cabinet.openBack1x12", "microphone2On") == ControlRole::onOff);
}

TEST_CASE("Variations exchange parts of an amp but not its kind", "[model][variations]") {
    CHECK(roleIn("amp.custom", "preamp") == ControlRole::fixed);
    for (const auto* part : {"preampTube", "toneStack", "powerTube", "transformer"}) {
        CAPTURE(part);
        CHECK(roleIn("amp.custom", part) == ControlRole::choice);
        CHECK(roleIn("amp.modernHighGain", part) == ControlRole::choice);
    }
    for (const auto* knob : {"bias", "sag", "presence", "depth"}) {
        CAPTURE(knob);
        CHECK(roleIn("amp.modernHighGain", knob) == ControlRole::shaping);
    }
    CHECK(roleIn("drive.midPushOverdrive", "diodes") == ControlRole::choice);
    CHECK(roleIn("drive.hardClipDistortion", "diodes") == ControlRole::choice);
}

TEST_CASE("A clean level knob comes before the master of an amp", "[model][variations]") {
    for (const auto* unit : valtor::engine::allUnitDescriptions()) {
        if (unit->id == "amp.custom") {
            const auto levels = outputLevelsOf(*unit);
            REQUIRE(levels.size() == 2);
            CHECK(unit->parameters[levels[0]].id == "level");
            CHECK(unit->parameters[levels[1]].id == "master");
        }
    }
}

TEST_CASE("Variations know the role of knobs they have never seen", "[model][variations]") {
    constexpr std::array<std::string_view, 3> tubes{"Bright", "Warm", "Loud"};
    const ParameterDescription tubeType{
        .id = "powerTubes",
        .name = "Power Tubes",
        .unitOfMeasure = "",
        .minimum = 0.0F,
        .maximum = 2.0F,
        .defaultValue = 0.0F,
        .choices = tubes,
    };
    constexpr ParameterDescription bias{
        .id = "bias",
        .name = "Bias",
        .unitOfMeasure = "%",
        .minimum = 0.0F,
        .maximum = 100.0F,
        .defaultValue = 50.0F,
    };
    const UnitDescription amp{
        .id = "amp.future",
        .name = "Future Amp",
        .category = UnitCategory::amp,
        .soundHint = "",
        .circuitHint = "",
        .tags = {},
        .parameters = {},
    };

    CHECK(roleOf(amp, tubeType) == ControlRole::choice);
    CHECK(roleOf(amp, bias) == ControlRole::shaping);
}

TEST_CASE("The level of one microphone is no output level", "[model][variations]") {
    const auto isOutput = [](std::string_view id) {
        return isOutputLevel({
            .id = id,
            .name = "",
            .unitOfMeasure = "dB",
            .minimum = -24.0F,
            .maximum = 12.0F,
            .defaultValue = 0.0F,
        });
    };

    CHECK(isOutput("level"));
    CHECK(isOutput("outputLevel"));
    CHECK(isOutput("master"));
    CHECK_FALSE(isOutput("inputLevel"));
    CHECK_FALSE(isOutput("microphone1Level"));
}
