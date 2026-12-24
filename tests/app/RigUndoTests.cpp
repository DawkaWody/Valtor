#include "plugin/ValtorProcessor.h"
#include "ui/MainView.h"

#include <catch2/catch_test_macros.hpp>

using valtor::plugin::ValtorProcessor;

namespace {

const juce::KeyPress undoKey{'z', juce::ModifierKeys::commandModifier, 0};
const juce::KeyPress redoKey{'y', juce::ModifierKeys::commandModifier, 0};

/// The view inside an editor, which handles the keys.
valtor::ui::MainView& viewIn(const juce::Component& editor) {
    for (auto* child : editor.getChildren()) {
        if (auto* view = dynamic_cast<valtor::ui::MainView*>(child)) {
            return *view;
        }
    }
    throw std::runtime_error{"No main view"};
}

} // namespace

TEST_CASE("Undo and redo keys change the rig", "[app][history]") {
    ValtorProcessor processor;
    const std::unique_ptr<juce::AudioProcessorEditor> editor{processor.createEditorAndMakeActive()};
    auto& view = viewIn(*editor);
    auto& rig = processor.rigController();
    const auto before = rig.snapshot();
    rig.removeUnit(rig.units().front().instanceId);
    const auto after = rig.snapshot();
    processor.rigHistory().record(after);

    CHECK(view.keyPressed(undoKey));
    CHECK(rig.snapshot() == before);
    CHECK(view.keyPressed(redoKey));
    CHECK(rig.snapshot() == after);

    processor.editorBeingDeleted(editor.get());
}

TEST_CASE("Loading a project starts a new history", "[app][history]") {
    ValtorProcessor processor;
    juce::MemoryBlock project;
    processor.getStateInformation(project);
    auto& rig = processor.rigController();
    rig.removeUnit(rig.units().front().instanceId);
    processor.rigHistory().record(rig.snapshot());

    processor.setStateInformation(project.getData(), static_cast<int>(project.getSize()));

    CHECK_FALSE(processor.rigHistory().canUndo());
}
