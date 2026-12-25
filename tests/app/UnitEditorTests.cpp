#include "engine/units/UnitRegistry.h"
#include "tests/support/CaptureBuilder.h"
#include "tests/support/TemporaryFolder.h"
#include "ui/units/ParameterKnob.h"
#include "ui/units/UnitEditor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <iterator>
#include <vector>

using Catch::Matchers::WithinRel;
using namespace valtor;
using valtor::tests::CaptureBuilder;

namespace {

juce::File juceFile(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return juce::File{juce::String::fromUTF8(
        reinterpret_cast<const char*>(text.data()), static_cast<int>(text.size())
    )}; // JUCE takes UTF-8 as char.
}

bool showsText(const juce::Component& component, const juce::String& text) {
    for (const auto* child : component.getChildren()) {
        const auto* const label = dynamic_cast<const juce::Label*>(child);
        if (label != nullptr && label->isVisible() && label->getText().contains(text)) {
            return true;
        }
    }
    return false;
}

} // namespace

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

/// What screen readers say too, because a button without a title uses its text.
std::vector<juce::String> visibleButtonTexts(const juce::Component& parent) {
    std::vector<juce::String> texts;
    for (const auto* child : parent.getChildren()) {
        const auto* const button = dynamic_cast<const juce::TextButton*>(child);
        if (button != nullptr && button->isVisible()) {
            CHECK(button->getTitle().isEmpty());
            texts.push_back(button->getButtonText());
        }
    }
    return texts;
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

TEST_CASE("UnitEditor explains what a capture needs", "[app][units]") {
    const tests::TemporaryFolder folder;
    auto fullAmp = CaptureBuilder::identity();
    fullAmp["metadata"] = {{"gear_type", "amp_cab"}};
    auto unplayable = CaptureBuilder::identity();
    unplayable["architecture"] = "ConvNet";
    engine::RigPlayer player;
    model::RigController rig{player};
    ui::UnitEditor editor{rig, nullptr};
    editor.setSize(616, 230);
    REQUIRE(rig.addUnit("amp.neuralCapture", 0).has_value());

    editor.show(rig.units().front());
    CHECK(showsText(editor, "No capture loaded"));
    CHECK(showsText(editor, "Load a capture file"));

    editor.loadFile(juceFile(CaptureBuilder::write(fullAmp, folder.path(), "full.nam")));
    editor.show(rig.units().front());
    CHECK(showsText(editor, "full.nam"));
    CHECK(showsText(editor, "Switch the cabinet off"));

    editor.loadFile(juceFile(CaptureBuilder::write(unplayable, folder.path(), "other.nam")));
    CHECK(showsText(editor, "This file can't be used: other.nam"));
    CHECK(showsText(editor, "can't play this type of capture"));
    CHECK(juce::String{rig.units().front().file}.endsWith("full.nam"));
}

TEST_CASE("UnitEditor says which buttons affect all scenes", "[app][units]") {
    engine::RigPlayer player;
    model::RigController rig{player};
    ui::UnitEditor editor{rig, nullptr};
    editor.setSize(616, 230);
    REQUIRE(rig.addUnit("amp.neuralCapture", 0).has_value());
    editor.show(rig.units().front());
    const std::vector<juce::String> plain{"Remove", "Load capture...", "Remove capture"};
    const std::vector<juce::String> shared{
        "Remove (all scenes)", "Load capture (all scenes)...", "Remove capture (all scenes)"
    };
    CHECK(visibleButtonTexts(editor) == plain);

    rig.selectScene(1);
    editor.updateValues(rig.units().front());

    CHECK(visibleButtonTexts(editor) == shared);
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
