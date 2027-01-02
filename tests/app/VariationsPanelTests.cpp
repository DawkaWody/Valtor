#include "plugin/ValtorProcessor.h"
#include "ui/MainView.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <thread>
#include <tuple>

using valtor::plugin::ValtorProcessor;
using namespace valtor;

namespace {

/// The plugin with its editor, in which the variations are open.
struct OpenVariations {
    OpenVariations()
        : editor(processor.createEditorAndMakeActive()) {
        view().setVariationsOpen(true);
    }

    ~OpenVariations() { closeEditor(); }

    OpenVariations(const OpenVariations&) = delete;
    OpenVariations& operator=(const OpenVariations&) = delete;
    OpenVariations(OpenVariations&&) = delete;
    OpenVariations& operator=(OpenVariations&&) = delete;

    void closeEditor() {
        if (editor != nullptr) {
            processor.editorBeingDeleted(editor.get());
            editor.reset();
        }
    }

    [[nodiscard]] ui::MainView& view() const {
        for (auto* child : editor->getChildren()) {
            if (auto* main = dynamic_cast<ui::MainView*>(child)) {
                return *main;
            }
        }
        throw std::runtime_error{"No main view"};
    }

    [[nodiscard]] ui::VariationsPanel& panel() const { return view().variationsPanel(); }

    /// Asks for variations and waits for them. A timer does the same in the app.
    void suggest() const {
        panel().suggest();
        while (panel().isWorking()) {
            std::this_thread::sleep_for(std::chrono::milliseconds{5});
            panel().update();
        }
        REQUIRE(panel().numVariations() > 0);
    }

    [[nodiscard]] model::RigSnapshot rig() { return processor.rigController().snapshot(); }

    [[nodiscard]] model::RigUnits savedUnits() {
        juce::MemoryBlock project;
        processor.getStateInformation(project);
        return unitsIn(project);
    }

    [[nodiscard]] model::RigUnits heardUnits() {
        juce::MemoryBlock state;
        processor.getHeardState(state);
        return unitsIn(state);
    }

    [[nodiscard]] static model::RigUnits unitsIn(const juce::MemoryBlock& state) {
        return model::rigStateFromJson(state.toString().toStdString())->units;
    }

    ValtorProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
};

const juce::KeyPress undoKey{'z', juce::ModifierKeys::commandModifier, 0};

void saveForReview(juce::Component& component, const juce::String& name) {
    const auto folder = juce::SystemStats::getEnvironmentVariable("VALTOR_SNAPSHOT_DIR", {});
    if (folder.isEmpty()) {
        return;
    }
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    const auto image = component.createComponentSnapshot(component.getLocalBounds());
    juce::PNGImageFormat{}.writeImageToStream(image, stream);
}

} // namespace

TEST_CASE(
    "A project saved while listening to a variation has the original", "[app][variations][slow]"
) {
    OpenVariations open;
    const auto original = open.savedUnits();
    open.suggest();

    open.panel().listenTo(0);

    CHECK(open.heardUnits() != original);
    CHECK(open.savedUnits() == original);
}

TEST_CASE("Keeping a variation is one undo step and listening is none", "[app][variations][slow]") {
    OpenVariations open;
    const auto original = open.rig();
    open.suggest();
    for (std::size_t i = 0; i < open.panel().numVariations(); ++i) {
        open.panel().listenTo(i);
    }
    CHECK_FALSE(open.processor.rigHistory().canUndo());
    const auto chosen = open.rig();

    open.panel().keep();

    CHECK(chosen != original);
    CHECK(open.rig() == chosen);
    CHECK(open.savedUnits() == open.heardUnits());
    CHECK(open.view().keyPressed(undoKey));
    CHECK(open.rig() == original);
    CHECK_FALSE(open.processor.rigHistory().canUndo());
}

TEST_CASE(
    "The original returns when the variations or the editor close", "[app][variations][slow]"
) {
    OpenVariations open;
    const auto original = open.rig();
    open.suggest();

    open.panel().listenTo(0);
    CHECK(open.panel().keyPressed(juce::KeyPress{juce::KeyPress::escapeKey}));
    CHECK_FALSE(open.panel().isVisible());
    CHECK(open.rig() == original);

    open.view().setVariationsOpen(true);
    open.suggest();
    open.panel().listenTo(0);
    CHECK(open.rig() != original);
    open.closeEditor();
    CHECK(open.rig() == original);
}

TEST_CASE("Undo while listening only goes back to the original", "[app][variations][slow]") {
    OpenVariations open;
    auto& rig = open.processor.rigController();
    rig.setParameter(rig.units()[2].instanceId, 0, 6.0F);
    open.processor.rigHistory().record(rig.snapshot());
    const auto original = open.rig();
    open.suggest();
    open.panel().listenTo(0);

    CHECK(open.view().keyPressed(undoKey));

    CHECK(open.rig() == original);
    CHECK(open.processor.rigHistory().canUndo());
}

TEST_CASE(
    "Choosing another scene ends listening and forgets the variations", "[app][variations][slow]"
) {
    OpenVariations open;
    const auto original = open.processor.rigController().state();
    open.suggest();
    open.panel().listenTo(0);

    open.view().sceneBar().choose(1); // Starts as a copy of the scene that plays.
    open.panel().update();

    const auto now = open.processor.rigController().state();
    CHECK(now.start.front().laterScenes.contains(1));
    for (std::size_t i = 0; i < now.start.size(); ++i) {
        CHECK(now.start[i].parameters == original.start[i].parameters);
        CHECK(now.start[i].laterScenes.at(1).parameters == original.start[i].parameters);
    }
    CHECK(open.panel().numVariations() == 0);
}

TEST_CASE("Loading a project ends listening", "[app][variations][slow]") {
    OpenVariations open;
    juce::MemoryBlock project;
    open.processor.getStateInformation(project);
    open.suggest();
    open.panel().listenTo(0);

    open.processor.setStateInformation(project.getData(), static_cast<int>(project.getSize()));
    open.panel().update();

    CHECK(open.heardUnits() == OpenVariations::unitsIn(project));
    CHECK(open.panel().numVariations() == 0);
}

TEST_CASE("Arrow keys go through the original and its variations", "[app][variations][slow]") {
    OpenVariations open;
    const auto original = open.rig();
    open.suggest();
    const juce::KeyPress right{juce::KeyPress::rightKey};
    const juce::KeyPress left{juce::KeyPress::leftKey};

    CHECK_FALSE(open.panel().keyPressed(left));
    CHECK(open.panel().keyPressed(right));
    const auto first = open.rig();
    CHECK(first != original);
    CHECK(open.panel().keyPressed(right));
    CHECK(open.rig() != first);
    CHECK(open.panel().keyPressed(left));
    CHECK(open.rig() == first);
    CHECK(open.panel().keyPressed(left));
    CHECK(open.rig() == original);
}

TEST_CASE("Locked units are left alone", "[app][variations][slow]") {
    OpenVariations open;
    const auto units = open.processor.rigController().units();
    const auto isAmp = [](const auto& unit) {
        return unit.description->id == "amp.sparklingClean";
    };
    const auto amp = *std::ranges::find_if(units, isAmp);
    open.panel().setLocked(amp.instanceId, true);
    open.suggest();

    for (std::size_t i = 0; i < open.panel().numVariations(); ++i) {
        open.panel().listenTo(i);
        const auto now = open.processor.rigController().units();
        CHECK(std::ranges::find_if(now, isAmp)->parameters == amp.parameters);
    }
}

TEST_CASE("The editor shows variations at the default and minimum size", "[app][editor][slow]") {
    OpenVariations open;
    auto& rig = open.processor.rigController();
    for (const auto* id :
         {"modulation.analogChorus", "modulation.opticalTremolo", "dynamics.pedalCompressor"}) {
        rig.addUnit(id, 0);
    }
    saveForReview(*open.editor, "variations-empty");
    open.suggest();
    open.panel().listenTo(1);

    for (const auto& [width, height, name] :
         {std::tuple{920, 660, "variations"}, std::tuple{640, 580, "variations-minimum"}}) {
        open.editor->setSize(width, height);
        CHECK(open.panel().getHeight() > 200);
        saveForReview(*open.editor, name);
    }
}
