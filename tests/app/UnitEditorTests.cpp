#include "engine/units/UnitRegistry.h"
#include "ui/units/ParameterKnob.h"
#include "ui/units/UnitEditor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinRel;
using namespace valtor;

TEST_CASE("UnitEditor can show every unit at the smallest size", "[app][units]") {
    engine::RigPlayer player;
    model::RigController rig{player};
    ui::UnitEditor editor{rig, nullptr};
    editor.setSize(616, 230);

    for (const auto* description : engine::allUnitDescriptions()) {
        CAPTURE(description->id);
        const auto id = rig.addUnit(description->id, 0);
        REQUIRE(id.has_value());
        editor.show(rig.units().front());

        int knobs = 0;
        for (const auto* child : editor.getChildren()) {
            if (dynamic_cast<const ui::ParameterKnob*>(child) != nullptr) {
                ++knobs;
                CHECK(editor.getLocalBounds().contains(child->getBounds()));
                CHECK(child->getHeight() >= 60);
            }
        }
        CHECK(knobs == static_cast<int>(description->parameters.size()));
    }
}

TEST_CASE("ParameterKnob keeps values on a logarithmic scale", "[app][units]") {
    const engine::ParameterDescription description{
        .id = "frequency",
        .name = "Frequency",
        .unitOfMeasure = "Hz",
        .minimum = 20.0F,
        .maximum = 20000.0F,
        .defaultValue = 1000.0F,
        .scale = engine::ParameterScale::logarithmic,
    };
    ui::ParameterKnob knob{description, juce::Colours::white};

    knob.setValue(440.0F);

    CHECK_THAT(knob.value(), WithinRel(440.0F, 0.001F));
}
