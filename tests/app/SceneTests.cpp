#include "model/rig/ParameterIds.h"
#include "plugin/ValtorProcessor.h"
#include "ui/MainView.h"

#include <catch2/catch_test_macros.hpp>

using valtor::plugin::ValtorProcessor;
using namespace valtor;

namespace {

constexpr int blockSize = 64;

/// The plugin with its editor and running sound.
struct OpenPlugin {
    OpenPlugin()
        : editor(processor.createEditorAndMakeActive()) {
        processor.prepareToPlay(48000.0, blockSize);
        play();
    }

    ~OpenPlugin() { processor.editorBeingDeleted(editor.get()); }

    OpenPlugin(const OpenPlugin&) = delete;
    OpenPlugin& operator=(const OpenPlugin&) = delete;
    OpenPlugin(OpenPlugin&&) = delete;
    OpenPlugin& operator=(OpenPlugin&&) = delete;

    void play() {
        juce::AudioBuffer<float> buffer{2, blockSize};
        buffer.clear();
        juce::MidiBuffer midi;
        processor.processBlock(buffer, midi);
    }

    [[nodiscard]] juce::RangedAudioParameter& parameter() {
        return *processor.parameterState().getParameter(model::parameter_ids::scene);
    }

    /// The number that the DAW sees, from 1.
    [[nodiscard]] int numberInDaw() {
        return juce::roundToInt(parameter().convertFrom0to1(parameter().getValue()));
    }

    void selectInDaw(int number) {
        parameter().setValueNotifyingHost(parameter().convertTo0to1(static_cast<float>(number)));
        play();
    }

    [[nodiscard]] ui::SceneBar& bar() {
        for (auto* child : editor->getChildren()) {
            if (auto* view = dynamic_cast<ui::MainView*>(child)) {
                return view->sceneBar();
            }
        }
        throw std::runtime_error{"No main view"};
    }

    [[nodiscard]] int playing() { return processor.rigController().scenes().selected; }

    ValtorProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
};

juce::KeyPress digit(char character) {
    return {character, juce::ModifierKeys::noModifiers, static_cast<juce::juce_wchar>(character)};
}

} // namespace

TEST_CASE("Number keys pressed anywhere in the window select scenes", "[app][scenes]") {
    OpenPlugin plugin;

    CHECK(plugin.editor->keyPressed(digit('3')));
    plugin.play();
    CHECK(plugin.playing() == 2);
    CHECK(plugin.numberInDaw() == 3);
    CHECK(plugin.editor->keyPressed(juce::KeyPress{juce::KeyPress::numberPad1}));
    plugin.play();
    CHECK(plugin.playing() == 0);

    CHECK_FALSE(plugin.editor->keyPressed(digit('9')));
    CHECK_FALSE(plugin.editor->keyPressed(
        juce::KeyPress{'2', juce::ModifierKeys::ctrlModifier, juce::juce_wchar{'2'}}
    ));
}

TEST_CASE("The DAW selects scenes, but not empty ones", "[app][scenes]") {
    OpenPlugin plugin;
    plugin.bar().choose(1);
    plugin.play();

    plugin.selectInDaw(1);
    CHECK(plugin.playing() == 0);
    plugin.selectInDaw(6);
    CHECK(plugin.playing() == 0);
    plugin.processor.notifyRigEdited(); // Leaves the DAW's choice alone.
    CHECK(plugin.numberInDaw() == 6);
    plugin.selectInDaw(2);
    CHECK(plugin.playing() == 1);
}

TEST_CASE("A project reopens in its scene", "[app][scenes]") {
    OpenPlugin plugin;
    plugin.bar().choose(4);
    juce::MemoryBlock project;
    plugin.processor.getStateInformation(project);

    OpenPlugin reopened;
    reopened.processor.setStateInformation(project.getData(), static_cast<int>(project.getSize()));
    reopened.play();

    CHECK(reopened.playing() == 4);
    CHECK(reopened.numberInDaw() == 5);
}

TEST_CASE("The scene parameter comes after those of earlier versions", "[app][scenes]") {
    const ValtorProcessor processor;

    const auto& all = processor.getParameters();

    const auto* last = dynamic_cast<juce::AudioProcessorParameterWithID*>(all.getLast());
    REQUIRE(last != nullptr);
    CHECK(last->paramID == "scene");
    CHECK(all.size() == engine::numAutomationSlots + 3);
}

TEST_CASE("Copy to puts the playing scene into the chosen one", "[app][scenes]") {
    OpenPlugin plugin;
    const auto& rig = plugin.processor.rigController();

    plugin.bar().setCopying(true);
    CHECK(plugin.editor->keyPressed(digit('2')));

    CHECK(plugin.playing() == 0);
    CHECK(rig.scenes().isUsed(1));
    CHECK(plugin.processor.rigHistory().canUndo());
    plugin.bar().choose(1); // Copying is over, so this selects.
    CHECK(plugin.playing() == 1);
}

TEST_CASE("Escape and Return end the renaming of a scene", "[app][scenes]") {
    OpenPlugin plugin;
    auto& field = plugin.bar().nameEditor();
    const auto name = [&plugin] { return plugin.processor.rigController().scenes().names[0]; };

    plugin.bar().startRenaming();
    CHECK(field.isVisible());
    field.setText(juce::String::fromUTF8("Solówka"));
    field.onReturnKey(); // Key presses would arrive here later.
    CHECK_FALSE(field.isVisible());
    CHECK(name() == "Solówka");

    plugin.bar().startRenaming();
    field.setText("x");
    field.onEscapeKey();
    CHECK_FALSE(field.isVisible());
    CHECK(name() == "Solówka");
}
