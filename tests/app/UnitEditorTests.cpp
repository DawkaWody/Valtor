#include "engine/units/UnitRegistry.h"
#include "ui/units/ParameterKnob.h"
#include "ui/units/UnitEditor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <iterator>
#include <vector>

using Catch::Matchers::WithinRel;
using namespace valtor;

namespace {

/// All knobs the user can see now, also inside panels.
std::vector<ui::ParameterKnob*> visibleKnobs(const juce::Component& parent) {
    std::vector<ui::ParameterKnob*> knobs;
    for (auto* child : parent.getChildren()) {
        if (!child->isVisible()) {
            continue;
        }
        if (auto* knob = dynamic_cast<ui::ParameterKnob*>(child)) {
            knobs.push_back(knob);
        } else {
            std::ranges::copy(visibleKnobs(*child), std::back_inserter(knobs));
        }
    }
    return knobs;
}

} // namespace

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

        const auto knobs = visibleKnobs(editor);
        for (const auto* knob : knobs) {
            const auto bounds = editor.getLocalArea(knob->getParentComponent(), knob->getBounds());
            CHECK(editor.getLocalBounds().contains(bounds));
            CHECK(knob->getHeight() >= 60);
        }
        // Movable microphones have a panel with its own tests.
        if (!ui::MicrophonePanel::canShow(rig.units().front())) {
            CHECK(knobs.size() == description->parameters.size());
        }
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
