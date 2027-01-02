#include "engine/units/UnitRegistry.h"
#include "engine/units/amp/CustomAmpUnit.h"
#include "tests/support/CaptureBuilder.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/VisibleParts.h"
#include "ui/units/ControlPages.h"
#include "ui/units/ParameterChoice.h"
#include "ui/units/ParameterKnob.h"
#include "ui/units/UnitEditor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <vector>

using Catch::Matchers::WithinRel;
using namespace valtor;
using valtor::tests::CaptureBuilder;
using valtor::tests::visibleParts;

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

/// Checks that all controls are inside the editor, large enough and side by side.
/// Returns how many there are.
std::size_t checkVisibleControls(const juce::Component& editor, int smallestKnob) {
    std::vector<juce::Rectangle<int>> places;
    const auto check = [&](const juce::Component& control, int smallestHeight) {
        const auto bounds = editor.getLocalArea(control.getParentComponent(), control.getBounds());
        CHECK(editor.getLocalBounds().contains(bounds));
        CHECK(bounds.getHeight() >= smallestHeight);
        for (const auto& place : places) {
            CHECK_FALSE(place.intersects(bounds));
        }
        places.push_back(bounds);
    };
    for (const auto* knob : visibleParts<ui::ParameterKnob>(editor)) {
        check(*knob, smallestKnob);
    }
    for (const auto* choice : visibleParts<ui::ParameterChoice>(editor)) {
        check(*choice, 46);
    }
    return places.size();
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

        const auto pages = visibleParts<ui::ControlPages>(editor);
        auto numControls = checkVisibleControls(editor, 60);
        if (!pages.empty() && pages.front()->hasPages()) {
            pages.front()->showPage(ui::ControlPages::Page::components);
            numControls += checkVisibleControls(editor, 46);
        }
        // Movable microphones have a panel with its own tests.
        if (!ui::MicrophonePanel::canShow(rig.units().front())) {
            CHECK(numControls == description->parameters.size());
        }
    }
}

TEST_CASE("UnitEditor shows components as lists on a page of their own", "[app][units]") {
    engine::RigPlayer player;
    model::RigController rig{player};
    ui::UnitEditor editor{rig, nullptr};
    editor.setSize(616, 230);
    int edits = 0;
    editor.onEdited = [&edits] { ++edits; };
    REQUIRE(rig.addUnit("amp.custom", 0).has_value());
    editor.show(rig.units().front());
    CHECK(visibleParts<ui::ParameterChoice>(editor).empty());

    visibleParts<ui::ControlPages>(editor).front()->showPage(ui::ControlPages::Page::components);
    const auto lists = visibleParts<ui::ParameterChoice>(editor);
    REQUIRE(lists.size() == 5);
    CHECK(lists.front()->choices() == juce::StringArray{"Clean", "Crunch", "High gain"});
    lists.front()->onChosen(2.0F);

    CHECK(edits == 1);
    CHECK(rig.units().front().parameters[engine::CustomAmpUnit::preamp] == 2.0F);
    editor.updateValues(rig.units().front());
    CHECK(lists.front()->value() == 2.0F);
    editor.show(rig.units().front()); // As after undo, which must not turn the page.
    CHECK(visibleParts<ui::ParameterChoice>(editor).size() == 5);
}

TEST_CASE("The lists of components work from the keyboard", "[app][units]") {
    const auto parameters = engine::CustomAmpUnit::staticDescription().parameters;
    ui::ParameterChoice list{parameters[engine::CustomAmpUnit::powerTube]};
    list.setValue(1.0F);
    std::vector<float> chosen;
    list.onChosen = [&chosen](float value) { chosen.push_back(value); };
    auto* const menu = visibleParts<juce::ComboBox>(list).front();
    CHECK(menu->getTitle() == "Power tubes");
    CHECK(menu->getWantsKeyboardFocus());

    CHECK(menu->keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK(list.value() == 2.0F);
    menu->setSelectedItemIndex(3, juce::sendNotificationSync); // Arrow keys report later.

    CHECK(chosen == std::vector<float>{3.0F});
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
