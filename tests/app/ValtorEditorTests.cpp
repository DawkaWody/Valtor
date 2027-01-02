#include "plugin/ValtorProcessor.h"
#include "tests/support/TemporaryFolder.h"
#include "ui/MainView.h"
#include "ui/theme/ValtorLookAndFeel.h"
#include "ui/units/ControlPages.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <tuple>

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

/// Turns to the front panel (0) or the components (1) wherever a unit has them.
void showControlPage(const juce::Component& parent, int page) {
    for (auto* child : parent.getChildren()) {
        if (auto* pages = dynamic_cast<valtor::ui::ControlPages*>(child)) {
            pages->showPage(static_cast<valtor::ui::ControlPages::Page>(page));
        } else {
            showControlPage(*child, page);
        }
    }
}

} // namespace

TEST_CASE("ValtorEditor opens, resizes and draws", "[app][editor]") {
    ValtorProcessor processor;
    const std::unique_ptr<juce::AudioProcessorEditor> editor{processor.createEditorAndMakeActive()};
    REQUIRE(editor != nullptr);

    editor->setSize(920, 660);
    const auto image = editor->createComponentSnapshot(editor->getLocalBounds());

    CHECK(image.getWidth() == 920);
    CHECK(image.getHeight() == 660);
    saveForReview(image, "editor");

    editor->setSize(640, 580); // The smallest size.
    saveForReview(editor->createComponentSnapshot(editor->getLocalBounds()), "editor-smallest");
    editor->setSize(920, 660);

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

TEST_CASE("ValtorEditor shows named scenes at the default and minimum size", "[app][editor]") {
    ValtorProcessor processor;
    auto& rig = processor.rigController();
    for (const auto& [scene, name] :
         {std::tuple{0, "Verse"}, std::tuple{1, "Chorus"}, std::tuple{3, "Long solo name"}}) {
        rig.selectScene(scene);
        rig.renameScene(scene, name);
    }
    const std::unique_ptr<juce::AudioProcessorEditor> editor{processor.createEditorAndMakeActive()};

    for (const auto& [width, height, name] :
         {std::tuple{920, 660, "scenes"}, std::tuple{640, 580, "scenes-minimum"}}) {
        editor->setSize(width, height);
        for (auto* child : editor->getChildren()) {
            if (auto* view = dynamic_cast<valtor::ui::MainView*>(child)) {
                view->sceneBar().setCopying(width == 920);
                if (width == 640) {
                    view->sceneBar().startRenaming();
                }
            }
        }
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        CHECK(image.getWidth() == width);
        saveForReview(image, name);
    }

    processor.editorBeingDeleted(editor.get());
}

TEST_CASE("ValtorEditor shows a capture at the default and minimum size", "[app][editor]") {
    ValtorProcessor processor;
    auto& rig = processor.rigController();
    const auto capture = rig.addUnit("amp.neuralCapture", 0);
    REQUIRE(capture.has_value());
    rig.selectScene(1);
    const std::unique_ptr<juce::AudioProcessorEditor> editor{processor.createEditorAndMakeActive()};

    for (const auto& [width, height, name] :
         {std::tuple{920, 660, "capture"}, std::tuple{640, 580, "capture-minimum"}}) {
        editor->setSize(width, height);
        for (auto* child : editor->getChildren()) {
            if (auto* view = dynamic_cast<valtor::ui::MainView*>(child)) {
                view->selectUnit(*capture);
            }
        }
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        CHECK(image.getWidth() == width);
        saveForReview(image, name);
    }

    processor.editorBeingDeleted(editor.get());
}

TEST_CASE("MainView shows the export quality in a DAW", "[app][editor]") {
    class SilentHost final : public valtor::ui::AutomationHost {
        void beginMove(int /*slot*/) override {}

        void move(int /*slot*/, float /*position*/) override {}

        void endMove(int /*slot*/) override {}
    };

    const valtor::tests::TemporaryFolder folder;
    valtor::model::QualitySetting quality{folder.path() / "quality.json"};
    SilentHost host;
    ValtorProcessor processor;
    valtor::ui::ValtorLookAndFeel lookAndFeel;
    valtor::ui::MainView view{
        processor.parameterState(),
        {
            .rig = processor.rigController(),
            .history = processor.rigHistory(),
            .audition = processor.variationAudition(),
            .automation = &host,
            .quality = quality,
            .libraryFolder = folder.path(),
        },
        {
            .inputPeak = processor.inputMeter(),
            .outputPeak = processor.outputMeter(),
            .tuner = {.samples = processor.inputTap(), .sampleRate = [] { return 48000.0; }},
        },
    };
    view.setLookAndFeel(&lookAndFeel);

    view.setSize(640, 580);
    const auto image = view.createComponentSnapshot(view.getLocalBounds());

    CHECK(image.getWidth() == 640);
    saveForReview(image, "daw-minimum");
    view.setLookAndFeel(nullptr);
}

TEST_CASE("ValtorEditor shows a split at the default and minimum size", "[app][editor]") {
    ValtorProcessor processor;
    auto& rig = processor.rigController();
    const auto unitCalled = [&rig](std::string_view id) {
        const auto units = rig.units();
        return std::ranges::find_if(
                   units, [id](const auto& unit) { return unit.description->id == id; }
        )->instanceId;
    };
    const auto cabinet = unitCalled("cabinet.openBack1x12");
    const auto amp = unitCalled("amp.sparklingClean");
    rig.addSplit(amp);
    rig.moveUnit(cabinet, {1, 0, 0});
    rig.addUnit("drive.midPushOverdrive", {0, 0, 1});
    const std::unique_ptr<juce::AudioProcessorEditor> editor{processor.createEditorAndMakeActive()};

    for (const auto& [width, height, name] :
         {std::tuple{920, 660, "split"}, std::tuple{640, 580, "split-minimum"}}) {
        editor->setSize(width, height);
        for (auto* child : editor->getChildren()) {
            if (auto* view = dynamic_cast<valtor::ui::MainView*>(child)) {
                view->selectUnit(rig.layout().splits[0].paths[1].mix.instanceId);
            }
        }
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        CHECK(image.getWidth() == width);
        saveForReview(image, name);
    }

    processor.editorBeingDeleted(editor.get());
}

TEST_CASE("ValtorEditor shows the components of amps and pedals at every size", "[app][editor]") {
    ValtorProcessor processor;
    auto& rig = processor.rigController();
    for (const auto* unitId : {"amp.custom", "amp.modernHighGain", "drive.midPushOverdrive"}) {
        REQUIRE(rig.addUnit(unitId, 0).has_value());
    }
    const auto units = rig.units();
    const std::unique_ptr<juce::AudioProcessorEditor> editor{processor.createEditorAndMakeActive()};

    for (const auto& [width, height] : {std::tuple{920, 660}, std::tuple{640, 580}}) {
        editor->setSize(width, height);
        for (std::size_t i = 0; i < 3; ++i) {
            for (const auto page : {0, 1}) {
                for (auto* child : editor->getChildren()) {
                    if (auto* view = dynamic_cast<valtor::ui::MainView*>(child)) {
                        view->selectUnit(units[i].instanceId);
                        showControlPage(*view, page);
                    }
                }
                const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
                CHECK(image.getWidth() == width);
                saveForReview(
                    image,
                    juce::String{"components-"} + units[i].description->id.data() + "-" +
                        juce::String{page} + "-" + juce::String{width}
                );
            }
        }
    }

    processor.editorBeingDeleted(editor.get());
}
