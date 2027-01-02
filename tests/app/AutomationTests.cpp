#include "plugin/ValtorProcessor.h"
#include "tests/support/VisibleParts.h"
#include "ui/units/ParameterKnob.h"
#include "ui/units/UnitEditor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using valtor::plugin::AutomationParameter;
using valtor::plugin::ValtorProcessor;
using namespace valtor;

namespace {

constexpr int blockSize = 64;

/// A rig with a single level unit whose knob has the first slot.
struct AutomatedPlugin {
    AutomatedPlugin() {
        processor.rigController().restore({{
            .unitId = "utility.level",
            .parameters = {{"level", -24.0F}},
            .file = {},
        }});
        unit = processor.rigController().units().front().instanceId;
        processor.rigController().assignAutomation(unit, 0);
        processor.notifyRigEdited();
        processor.prepareToPlay(48000.0, blockSize);
    }

    [[nodiscard]] juce::RangedAudioParameter& slot(int index) {
        return *processor.parameterState().getParameter(AutomationParameter::idFor(index));
    }

    void play() {
        juce::AudioBuffer<float> buffer{2, blockSize};
        buffer.clear();
        juce::MidiBuffer midi;
        processor.processBlock(buffer, midi);
    }

    [[nodiscard]] float knob() { return processor.rigController().units().front().parameters[0]; }

    ValtorProcessor processor;
    model::InstanceId unit = 0;
};

class RecordingHost final : public ui::AutomationHost {
public:
    void beginMove(int slot) override { events.add("begin " + juce::String{slot}); }

    void move(int slot, float position) override {
        events.add("move " + juce::String{slot} + " " + juce::String{position, 2});
    }

    void endMove(int slot) override { events.add("end " + juce::String{slot}); }

    juce::StringArray events;
};

} // namespace

TEST_CASE("A DAW sees the name and value of an automated knob", "[app][automation]") {
    AutomatedPlugin plugin;

    CHECK(plugin.slot(0).getName(100) == "Level: Level");
    CHECK_THAT(plugin.slot(0).getValue(), WithinAbs(0.5, 1e-4));
    CHECK(plugin.slot(0).getText(0.5F, 0) == "-24.00 dB");
    CHECK_THAT(plugin.slot(0).getValueForText("12"), WithinAbs(1.0, 1e-4));
    CHECK(plugin.slot(1).getName(100) == "Slot 2");
}

TEST_CASE("A DAW moves an automated knob", "[app][automation]") {
    AutomatedPlugin plugin;
    plugin.play();
    CHECK_THAT(plugin.knob(), WithinAbs(-24.0, 0.01));

    plugin.slot(0).setValueNotifyingHost(1.0F);
    plugin.play();

    CHECK_THAT(plugin.knob(), WithinAbs(12.0, 0.01));
}

TEST_CASE("A project with automation reopens with the same knobs", "[app][automation]") {
    AutomatedPlugin plugin;
    juce::MemoryBlock project;
    plugin.processor.getStateInformation(project);

    AutomatedPlugin reopened;
    reopened.slot(0).setValueNotifyingHost(1.0F);
    reopened.processor.setStateInformation(project.getData(), static_cast<int>(project.getSize()));
    reopened.play();

    CHECK_THAT(reopened.knob(), WithinAbs(-24.0, 0.01));
    CHECK_THAT(reopened.slot(0).getValue(), WithinAbs(0.5, 1e-4));
}

TEST_CASE("Turning an automated knob by hand tells the DAW", "[app][automation]") {
    engine::RigPlayer player;
    model::RigController rig{player};
    RecordingHost host;
    ui::UnitEditor editor{rig, &host};
    rig.addUnit("utility.level", 0);
    editor.show(rig.units().front());
    editor.toggleAutomation(0);
    editor.show(rig.units().front());

    const auto knobs = tests::visibleParts<ui::ParameterKnob>(editor);
    REQUIRE(knobs.size() == 1);
    knobs.front()->onEditStarted();
    knobs.front()->onValueChange(12.0F);
    knobs.front()->onEditFinished();

    CHECK(host.events == juce::StringArray{"begin 0", "move 0 1.00", "end 0"});
    editor.toggleAutomation(0);
    CHECK(rig.units().front().automationSlots.front() == engine::noAutomationSlot);
}

TEST_CASE("The unit editor follows a knob moved by the DAW", "[app][automation]") {
    engine::RigPlayer player;
    model::RigController rig{player};
    ui::UnitEditor editor{rig, nullptr};
    const auto id = rig.addUnit("utility.level", 0).value();
    editor.show(rig.units().front());

    rig.setParameter(id, 0, -10.0F);
    editor.updateValues(rig.units().front());

    const auto knobs = tests::visibleParts<ui::ParameterKnob>(editor);
    REQUIRE(knobs.size() == 1);
    CHECK_THAT(knobs.front()->value(), WithinAbs(-10.0, 0.01));
}
