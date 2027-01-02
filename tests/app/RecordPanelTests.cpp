#include "standalone/StandaloneView.h"
#include "standalone/practice/PracticePanel.h"
#include "standalone/recorder/RecordPanel.h"
#include "tests/support/RecordingStudio.h"
#include "ui/theme/Colours.h"
#include "ui/theme/ValtorLookAndFeel.h"

#include <catch2/catch_test_macros.hpp>

using valtor::standalone::PracticePanel;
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

/// A window that exists only in memory and always has the focus, so that JUCE delivers
/// keys as it does in the app.
class FakeWindow final : public juce::ComponentPeer {
public:
    explicit FakeWindow(juce::Component& content)
        : ComponentPeer(content, 0) {}

    [[nodiscard]] void* getNativeHandle() const override { return nullptr; }

    void setVisible(bool /*shouldBeVisible*/) override {}

    void setTitle(const juce::String& /*title*/) override {}

    void setBounds(const juce::Rectangle<int>& newBounds, bool /*isFull*/) override {
        bounds = newBounds;
    }

    [[nodiscard]] juce::Rectangle<int> getBounds() const override { return bounds; }

    juce::Point<float> localToGlobal(juce::Point<float> position) override { return position; }

    juce::Point<float> globalToLocal(juce::Point<float> position) override { return position; }

    using ComponentPeer::globalToLocal;
    using ComponentPeer::localToGlobal;

    void setMinimised(bool /*shouldBeMinimised*/) override {}

    [[nodiscard]] bool isMinimised() const override { return false; }

    [[nodiscard]] bool isShowing() const override { return true; }

    void setFullScreen(bool /*shouldBeFullScreen*/) override {}

    [[nodiscard]] bool isFullScreen() const override { return false; }

    void setIcon(const juce::Image& /*icon*/) override {}

    [[nodiscard]] bool contains(juce::Point<int> /*position*/, bool /*inChild*/) const override {
        return true;
    }

    [[nodiscard]] OptionalBorderSize getFrameSizeIfPresent() const override { return {}; }

    [[nodiscard]] juce::BorderSize<int> getFrameSize() const override { return {}; }

    bool setAlwaysOnTop(bool /*alwaysOnTop*/) override { return true; }

    void toFront(bool /*takeFocus*/) override {}

    void toBehind(ComponentPeer* /*other*/) override {}

    [[nodiscard]] bool isFocused() const override { return true; }

    void grabFocus() override {}

    void repaint(const juce::Rectangle<int>& /*area*/) override {}

    void performAnyPendingRepaintsNow() override {}

    void setAlpha(float /*alpha*/) override {}

    juce::StringArray getAvailableRenderingEngines() override { return {}; }

    void textInputRequired(juce::Point<int> /*place*/, juce::TextInputTarget& /*field*/) override {}

private:
    juce::Rectangle<int> bounds;
};

/// Passes keys on to both panels like StandaloneView, which needs a real audio device.
class PanelWindow final : public juce::Component {
public:
    PanelWindow(RecordPanel& recordPanel, PracticePanel& practicePanel)
        : record(recordPanel)
        , practice(practicePanel) {
        addAndMakeVisible(record);
        addAndMakeVisible(practice);
        setBounds(0, 0, 628, 2 * StandaloneView::toolPanelHeight);
        record.setBounds(getLocalBounds().removeFromTop(StandaloneView::toolPanelHeight));
        practice.setBounds(getLocalBounds().removeFromBottom(StandaloneView::toolPanelHeight));
        setVisible(true);
        addToDesktop(0);
    }

    ~PanelWindow() override { removeFromDesktop(); }

    bool keyPressed(const juce::KeyPress& key) override {
        return record.keyPressed(key) || practice.keyPressed(key);
    }

    void press(juce::juce_wchar letter) {
        getPeer()->handleKeyPress(
            {static_cast<int>(juce::CharacterFunctions::toUpperCase(letter)), 0, letter}
        );
    }

private:
    juce::ComponentPeer* createNewPeer(const juce::DesktopWindowOptions& /*options*/) override {
        return new FakeWindow{*this};
    }

    RecordPanel& record;
    PracticePanel& practice;
};

template <typename Control>
Control* findTitled(const juce::Component& parent, const juce::String& title) {
    for (auto* child : parent.getChildren()) {
        auto* control = dynamic_cast<Control*>(child);
        if (control != nullptr && control->getTitle() == title) {
            return control;
        }
        if (auto* inside = findTitled<Control>(*child, title)) {
            return inside;
        }
    }
    return nullptr;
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
    RecordPanel panel{*studio.desk, studio.settings};
    draw(panel, "record-empty");
    checkLayout(panel);

    studio.playBlock();
    click(panel, "Record (R)");
    REQUIRE(studio.desk->isRecording());
    studio.playUntil([&] { return studio.desk->recorder().seconds() >= 0.1; });
    draw(panel, "record-running");
    click(panel, "Stop (R)");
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
    RecordPanel panel{*studio.desk, studio.settings};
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
    RecordPanel panel{*studio.desk, studio.settings};

    draw(panel, "record-low-disk");

    CHECK(studio.desk->secondsLeftOnDisk() < 600.0);
}

TEST_CASE("RecordPanel records with R, but not while the user types", "[app][editor]") {
    RecordingStudio studio;
    studio.guitarLevel = 0.0F;
    studio.playBlock();
    studio.desk->recorder().startCue().setStartOnFirstNote();
    studio.settings.setValue("recorderStart", 100);
    RecordPanel panel{*studio.desk, studio.settings};
    PracticePanel practice{{
        .metronome = studio.metronome,
        .looper = studio.looper,
        .settings = studio.settings,
        .rig = studio.processor.rigController(),
        .history = studio.processor.rigHistory(),
        .audition = studio.processor.variationAudition(),
    }};
    panel.setDetailsOpen(true);
    PanelWindow window{panel, practice};
    auto* name = findTitled<juce::TextEditor>(panel, "Name of the session");
    auto* sessions = findTitled<juce::ComboBox>(panel, "Session");
    REQUIRE((name != nullptr && sessions != nullptr));

    name->grabKeyboardFocus();
    REQUIRE(name->hasKeyboardFocus(true));
    name->clear();
    for (const char character : {'R', 'r', 'M', 'm', 'L', 'l', '1'}) {
        window.press(character);
    }
    CHECK(name->getText() == "RrMmLl1");
    CHECK_FALSE(studio.desk->isRecording());
    CHECK_FALSE(studio.metronome.isOn());

    sessions->grabKeyboardFocus();
    REQUIRE(sessions->hasKeyboardFocus(true));
    window.press('m');
    window.press('r');
    CHECK(studio.metronome.isOn());
    CHECK(studio.desk->isRecording());
}

TEST_CASE("RecordPanel shows what it waits for and remembers the choice", "[app][editor]") {
    RecordingStudio studio;
    studio.guitarLevel = 0.0F;
    studio.playBlock();
    {
        RecordPanel panel{*studio.desk, studio.settings};
        auto* start = findTitled<juce::ComboBox>(panel, "Start of the recording");
        REQUIRE(start != nullptr);
        start->setSelectedId(3, juce::sendNotificationSync);
        click(panel, "Record (R)");
        studio.playUntil([&] { return studio.desk->recorder().startCue().beatsLeft() > 0; });
        draw(panel, "record-count-in");
        checkLayout(panel);
        click(panel, "Cancel (R)");
        studio.playUntil([&] { return !studio.desk->isRecording(); });
        panel.refresh();
        start->setSelectedId(100, juce::sendNotificationSync);
        click(panel, "Record (R)");
        studio.playUntil([&] { return studio.desk->recorder().isWaiting(); });
        draw(panel, "record-first-note");
        click(panel, "Cancel (R)");
        studio.playUntil([&] { return !studio.desk->isRecording(); });
    }

    const RecordPanel panel{*studio.desk, studio.settings};

    CHECK(findTitled<juce::ComboBox>(panel, "Start of the recording")->getSelectedId() == 100);
}
