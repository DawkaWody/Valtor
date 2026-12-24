#include "plugin/ValtorProcessor.h"

#include <catch2/catch_test_macros.hpp>

using valtor::plugin::ValtorProcessor;

namespace {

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

TEST_CASE("ValtorEditor opens, resizes and draws", "[app][editor]") {
    ValtorProcessor processor;
    const std::unique_ptr<juce::AudioProcessorEditor> editor{processor.createEditorAndMakeActive()};
    REQUIRE(editor != nullptr);

    editor->setSize(920, 580);
    const auto image = editor->createComponentSnapshot(editor->getLocalBounds());

    CHECK(image.getWidth() == 920);
    CHECK(image.getHeight() == 580);
    saveForReview(image, "editor");

    processor.editorBeingDeleted(editor.get()); // Every owner of an editor must do this.
}
