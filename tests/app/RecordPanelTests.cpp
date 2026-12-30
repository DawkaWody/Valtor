#include "standalone/StandaloneView.h"
#include "standalone/recorder/RecordPanel.h"
#include "tests/support/RecordingStudio.h"
#include "ui/theme/Colours.h"
#include "ui/theme/ValtorLookAndFeel.h"

#include <catch2/catch_test_macros.hpp>

using valtor::standalone::RecordPanel;
using valtor::standalone::StandaloneView;
using valtor::tests::RecordingStudio;

namespace {

/// Draws the panel as in the smallest window, and saves the picture for a person to look
/// at if VALTOR_SNAPSHOT_DIR is set.
juce::Image draw(RecordPanel& panel, const juce::String& name) {
    valtor::ui::ValtorLookAndFeel lookAndFeel;
    panel.setLookAndFeel(&lookAndFeel);
    panel.refresh();
    panel.setSize(628, StandaloneView::toolPanelHeight);
    juce::Image image{juce::Image::RGB, panel.getWidth(), panel.getHeight(), true};
    {
        juce::Graphics graphics{image};
        graphics.fillAll(valtor::ui::colours::panel);
        panel.paintEntireComponent(graphics, false);
    }
    panel.setLookAndFeel(nullptr);

    const auto folder = juce::SystemStats::getEnvironmentVariable("VALTOR_SNAPSHOT_DIR", {});
    if (folder.isNotEmpty()) {
        const auto file = juce::File{folder}.getChildFile(name + ".png");
        file.deleteFile();
        juce::FileOutputStream stream{file};
        REQUIRE(stream.openedOk());
        juce::PNGImageFormat{}.writeImageToStream(image, stream);
    }
    return image;
}

/// The first visible button with this text.
juce::Button* findButton(const juce::Component& parent, const juce::String& text) {
    for (auto* child : parent.getChildren()) {
        if (!child->isVisible()) {
            continue;
        }
        auto* button = dynamic_cast<juce::Button*>(child);
        if (button != nullptr && button->getButtonText() == text) {
            return button;
        }
        if (auto* inside = findButton(*child, text)) {
            return inside;
        }
    }
    return nullptr;
}

void click(const juce::Component& parent, const juce::String& text) {
    auto* button = findButton(parent, text);
    REQUIRE(button != nullptr);
    REQUIRE(button->onClick);
    button->onClick();
}

/// Everything visible must lie inside its parent and have some size.
void checkLayout(const juce::Component& parent) {
    for (const auto* child : parent.getChildren()) {
        if (child->isVisible()) {
            INFO(child->getName() << " " << child->getBounds().toString());
            CHECK(parent.getLocalBounds().contains(child->getBounds()));
            CHECK_FALSE(child->getBounds().isEmpty());
        }
    }
}

} // namespace

TEST_CASE("RecordPanel shows recording, takes and details in little space", "[app][editor]") {
    RecordingStudio studio;
    RecordPanel panel{*studio.desk};
    draw(panel, "record-empty");
    checkLayout(panel);

    studio.playBlock();
    click(panel, "Record");
    REQUIRE(studio.desk->isRecording());
    studio.playUntil([&] { return studio.desk->recorder().seconds() >= 0.1; });
    draw(panel, "record-running");
    click(panel, "Stop");
    studio.playUntil([&] { return !studio.desk->isRecording(); });
    studio.recordTake();
    studio.desk->edit([](valtor::model::Session& session) {
        session.takes.front().name = "Verse, clean";
        session.takes.front().rating = 4;
        session.takes.front().lengthSeconds = 83.0;
        session.notes = "Capo on 2";
    });
    studio.desk->loadRig(studio.shelf->session().takes.front());
    panel.refresh();
    panel.selectTake(0);
    draw(panel, "record-takes");
    checkLayout(panel);

    panel.setDetailsOpen(true);
    draw(panel, "record-details");
    checkLayout(panel);
    CHECK(panel.getHeight() == StandaloneView::toolPanelHeight);
}

TEST_CASE("RecordPanel deletes the selected take only after a question", "[app][editor]") {
    RecordingStudio studio;
    studio.hasTrash = false;
    studio.recordTake();
    RecordPanel panel{*studio.desk};
    panel.setSize(628, StandaloneView::toolPanelHeight);

    click(panel, "Delete");
    panel.refresh();
    CHECK(studio.shelf->session().takes.size() == 1);
    draw(panel, "record-question");
    CHECK(findButton(panel, "Cancel") != nullptr);
    studio.desk->answer(true);
    panel.refresh();

    CHECK(studio.shelf->session().takes.empty());
    CHECK(findButton(panel, "Cancel") == nullptr);
}

TEST_CASE("RecordPanel warns when the disk is almost full", "[app][editor]") {
    RecordingStudio studio;
    studio.freeBytes = juce::int64{200} * 1024 * 1024;
    RecordPanel panel{*studio.desk};

    draw(panel, "record-low-disk");

    CHECK(studio.desk->secondsLeftOnDisk() < 600.0);
}
