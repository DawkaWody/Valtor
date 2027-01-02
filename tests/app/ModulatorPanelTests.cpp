#include "plugin/ValtorProcessor.h"
#include "ui/MainView.h"
#include "ui/modulators/ModulatorPanel.h"
#include "ui/units/KnobMenu.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <vector>

using Catch::Matchers::WithinAbs;
using valtor::engine::LfoSetting;
using valtor::engine::ModulatorKind;
using valtor::engine::SequencerSetting;
using namespace valtor;

namespace {

/// A level unit, a cabinet and the panel at its smallest size.
struct Fixture {
    Fixture() {
        rig.restore(
            {{.unitId = "utility.level", .parameters = {}, .file = {}},
             {.unitId = "cabinet.openBack1x12", .parameters = {}, .file = {}}}
        );
        level = rig.units()[0].instanceId;
        panel.setSize(616, 230);
        panel.onEdited = [this] { ++numEdits; };
    }

    [[nodiscard]] std::optional<float> amount(int modulator) const {
        return rig.units()[0].modulation[0].amounts.at(static_cast<std::size_t>(modulator));
    }

    engine::RigPlayer player;
    model::RigController rig{player};
    model::InstanceId level = 0;
    ui::ModulatorPanel panel{rig};
    int numEdits = 0;
};

/// The items of a menu and its submenus that can be chosen.
std::vector<juce::PopupMenu::Item> itemsOf(const juce::PopupMenu& menu) {
    std::vector<juce::PopupMenu::Item> items;
    for (juce::PopupMenu::MenuItemIterator iterator{menu, true}; iterator.next();) {
        const auto& item = iterator.getItem();
        if (item.subMenu == nullptr && !item.isSeparator && !item.isSectionHeader) {
            items.push_back(item);
        }
    }
    return items;
}

juce::PopupMenu::Item
itemCalled(const std::vector<juce::PopupMenu::Item>& items, const juce::String& text) {
    for (const auto& item : items) {
        if (item.text == text) {
            return item;
        }
    }
    throw std::runtime_error{"There is no item called " + text.toStdString()};
}

/// Saves the picture for a person to look at if VALTOR_SNAPSHOT_DIR is set.
void saveForReview(const juce::Image& image, const juce::String& name) {
    const auto folder = juce::SystemStats::getEnvironmentVariable("VALTOR_SNAPSHOT_DIR", {});
    if (folder.isEmpty()) {
        return;
    }
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    juce::PNGImageFormat{}.writeImageToStream(image, stream);
}

} // namespace

TEST_CASE("ModulatorPanel adds, selects and removes modulators", "[app][modulators]") {
    Fixture fixture;
    auto& panel = fixture.panel;
    CHECK(panel.controls() == nullptr);

    panel.add(ModulatorKind::lfo);
    panel.add(ModulatorKind::stepSequencer);
    panel.update();
    CHECK(panel.selected() == 1);

    panel.select(0);
    panel.removeSelected();
    panel.update();

    CHECK(panel.selected() == 1);
    CHECK(fixture.rig.modulators().size() == 1);
    CHECK(fixture.numEdits == 3);
}

TEST_CASE("ModulatorPanel edits settings and the knobs that are moved", "[app][modulators]") {
    Fixture fixture;
    auto& panel = fixture.panel;
    panel.add(ModulatorKind::stepSequencer);
    panel.update();

    panel.controls()->stepLevels().bar(1).setValue(-40.0, juce::sendNotificationSync);
    panel.targets()->toggle(fixture.level, 0);
    panel.update();
    REQUIRE(panel.targets()->numTargets() == 1);
    CHECK(fixture.amount(0) == 0.25F);
    panel.targets()->amountSlider(0).setValue(-75.0, juce::sendNotificationSync);

    const auto sequencer = fixture.rig.modulators().front();
    CHECK(sequencer.parameters.at(std::size_t{SequencerSetting::firstLevel} + 1) == -40.0F);
    CHECK_THAT(fixture.amount(0).value(), WithinAbs(-0.75, 1e-6));
    CHECK(fixture.numEdits == 4);
}

TEST_CASE("ModulatorPanel shows the rate or the note length", "[app][modulators]") {
    Fixture fixture;
    auto& panel = fixture.panel;
    panel.add(ModulatorKind::lfo);
    panel.update();
    CHECK(panel.controls()->controlFor(LfoSetting::rate)->isVisible());
    CHECK_FALSE(panel.controls()->controlFor(LfoSetting::length)->isVisible());

    fixture.rig.setModulatorParameter(0, LfoSetting::sync, 1.0F);
    panel.update();

    CHECK_FALSE(panel.controls()->controlFor(LfoSetting::rate)->isVisible());
    CHECK(panel.controls()->controlFor(LfoSetting::length)->isVisible());
}

TEST_CASE("ModulatorPanel offers only knobs to move", "[app][modulators]") {
    Fixture fixture;
    fixture.panel.add(ModulatorKind::lfo);
    fixture.panel.update();

    const auto items = itemsOf(fixture.panel.targets()->makeMenu());

    std::size_t numKnobs = 0;
    for (const auto& unit : fixture.rig.units()) {
        for (const auto& parameter : unit.description->parameters) {
            numKnobs += parameter.choices.empty() ? 1U : 0U;
        }
    }
    CHECK(items.size() == numKnobs);
}

TEST_CASE("The menu of a knob assigns modulators", "[app][modulators]") {
    Fixture fixture;
    int numEdits = 0;
    const ui::ParameterEdits edits{fixture.rig, nullptr, fixture.rig.units().front(), [&numEdits] {
                                       ++numEdits;
                                   }};

    itemCalled(itemsOf(ui::makeKnobMenu(edits, 0)), "New modulator: LFO").action();
    CHECK(fixture.amount(0) == 0.25F);

    const auto items = itemsOf(ui::makeKnobMenu(edits, 0));
    const auto item = itemCalled(items, "Move with 1 LFO");
    CHECK(item.isTicked);
    item.action();

    CHECK_FALSE(fixture.amount(0).has_value());
    CHECK(fixture.rig.modulators().size() == 1);
    CHECK(numEdits == 2);
}

TEST_CASE("The keyboard opens the menu of a knob and turns it", "[app][modulators]") {
    const Fixture fixture;
    const auto& description = fixture.rig.units().front().description->parameters.front();
    ui::ParameterKnob knob{description, juce::Colours::white};
    knob.setValue(0.0F);
    int numRequests = 0;
    knob.onMenuRequested = [&numRequests] { ++numRequests; };
    juce::Component* dial = nullptr;
    for (auto* child : knob.getChildren()) {
        if (dynamic_cast<juce::Slider*>(child) != nullptr) {
            dial = child;
        }
    }
    REQUIRE(dial != nullptr);

    CHECK(dial->getWantsKeyboardFocus());
    CHECK(dial->keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    CHECK(knob.value() > 0.0F);
    CHECK(knob.keyPressed(
        juce::KeyPress{juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0}
    ));
    CHECK(numRequests == 1);
}

TEST_CASE("Every modulator fits into the panel at the smallest size", "[app][modulators]") {
    Fixture fixture;
    auto& panel = fixture.panel;
    const bool isSynced = GENERATE(false, true);
    for (const auto kind :
         {ModulatorKind::lfo, ModulatorKind::envelopeFollower, ModulatorKind::stepSequencer}) {
        CAPTURE(static_cast<int>(kind), isSynced);
        panel.add(kind);
        if (isSynced && kind != ModulatorKind::envelopeFollower) {
            fixture.rig.setModulatorParameter(*panel.selected(), LfoSetting::sync, 1.0F);
        }
        panel.update();

        auto& controls = *panel.controls();
        for (const auto* child : controls.getChildren()) {
            if (child->isVisible()) {
                CHECK(controls.getLocalBounds().contains(child->getBounds()));
                CHECK(child->getHeight() >= 22);
                CHECK(child->getWidth() >= 60);
            }
        }
        if (kind == ModulatorKind::stepSequencer) {
            CHECK(controls.stepLevels().getHeight() >= 40);
        }
    }
}

TEST_CASE("The main view undoes edits of modulators", "[app][modulators][editor]") {
    plugin::ValtorProcessor processor;
    const std::unique_ptr<juce::AudioProcessorEditor> editor{processor.createEditorAndMakeActive()};
    auto* view = dynamic_cast<ui::MainView*>(editor->getChildComponent(0));
    REQUIRE(view != nullptr);
    view->setModulatorsOpen(true);

    view->modulatorPanel().add(ModulatorKind::lfo);
    CHECK(processor.rigController().modulators().size() == 1);
    view->keyPressed(juce::KeyPress{'z', juce::ModifierKeys::commandModifier, 0});

    CHECK(processor.rigController().modulators().empty());
    processor.editorBeingDeleted(editor.get());
}

TEST_CASE("Modulators can be looked at in the editor", "[app][modulators][editor]") {
    plugin::ValtorProcessor processor;
    auto& rig = processor.rigController();
    for (int i = 0; i < 8; ++i) {
        rig.addModulator(static_cast<ModulatorKind>(i % 3));
    }
    const auto amp = rig.units()[2];
    for (int knob = 0; knob < 4; ++knob) {
        rig.setModulation(amp.instanceId, knob, 1, 0.3F);
        rig.setModulation(amp.instanceId, knob, 2, knob % 2 == 0 ? 0.4F : -0.4F);
    }
    rig.setModulation(rig.units()[3].instanceId, 2, 0, -0.5F);
    rig.setModulation(rig.units()[6].instanceId, 0, 0, 0.5F);
    processor.prepareToPlay(48000.0, 64);
    juce::AudioBuffer<float> buffer{2, 64};
    juce::MidiBuffer midi;
    for (int i = 0; i < 150; ++i) {
        for (int sample = 0; sample < 64; ++sample) {
            buffer.setSample(0, sample, sample < 32 ? 0.1F : -0.1F);
        }
        processor.processBlock(buffer, midi);
    }
    const std::unique_ptr<juce::AudioProcessorEditor> editor{processor.createEditorAndMakeActive()};
    auto* view = dynamic_cast<ui::MainView*>(editor->getChildComponent(0));
    REQUIRE(view != nullptr);

    for (const auto& [width, height, suffix] :
         {std::tuple{920, 660, ""}, std::tuple{640, 580, "-minimum"}}) {
        editor->setSize(width, height);
        for (int i = 0; i < 3; ++i) {
            view->modulatorPanel().select(i);
            view->setModulatorsOpen(true);
            const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
            CHECK(image.getWidth() == width);
            saveForReview(image, "modulator-" + juce::String{i + 1} + suffix);
        }
        view->setModulatorsOpen(false);
        for (const int unit : {2, 3, 6}) {
            view->selectUnit(rig.units()[static_cast<std::size_t>(unit)].instanceId);
            saveForReview(
                editor->createComponentSnapshot(editor->getLocalBounds()),
                "modulated-unit-" + juce::String{unit} + suffix
            );
        }
    }
    processor.editorBeingDeleted(editor.get());
}
