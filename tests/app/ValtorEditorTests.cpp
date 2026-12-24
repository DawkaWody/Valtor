#include "plugin/ValtorProcessor.h"
#include "ui/MainView.h"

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

    editor->setSize(920, 620);
    const auto image = editor->createComponentSnapshot(editor->getLocalBounds());

    CHECK(image.getWidth() == 920);
    CHECK(image.getHeight() == 620);
    saveForReview(image, "editor");

    editor->setSize(640, 540); // The smallest size.
    saveForReview(editor->createComponentSnapshot(editor->getLocalBounds()), "editor-smallest");
    editor->setSize(920, 620);

    for (auto* child : editor->getChildren()) {
        if (auto* view = dynamic_cast<valtor::ui::MainView*>(child)) {
            using Page = valtor::ui::BrowserView::Page;
            view->setBrowserOpen(true);
            for (const auto page : {Page::units, Page::presets}) {
                view->browserView().showPage(page);
                const auto name = page == Page::units ? "browser-units" : "browser-presets";
                saveForReview(editor->createComponentSnapshot(editor->getLocalBounds()), name);
            }
        }
    }

    processor.editorBeingDeleted(editor.get()); // Every owner of an editor must do this.
}
