#include "standalone/practice/BackingTrackPanel.h"
#include "standalone/practice/TrackPositionBar.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/TrackFiles.h"
#include "ui/theme/Colours.h"
#include "ui/theme/ValtorLookAndFeel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <stdexcept>

using Catch::Matchers::WithinAbs;
using namespace valtor::standalone;
using namespace valtor::tests;

namespace {

// The smallest window, less the space at its sides, and the height of a tool panel.
constexpr int panelWidth = 640 - 2 * 6;
constexpr int panelHeight = 150;

/// Saves the picture for a person to look at if VALTOR_SNAPSHOT_DIR is set.
void saveForReview(juce::Component& panel, const juce::String& name) {
    const auto folder = juce::SystemStats::getEnvironmentVariable("VALTOR_SNAPSHOT_DIR", {});
    if (folder.isEmpty()) {
        return;
    }
    const juce::Image image{juce::Image::RGB, panel.getWidth(), panel.getHeight(), true};
    juce::Graphics graphics{image};
    graphics.fillAll(valtor::ui::colours::panel);
    panel.paintEntireComponent(graphics, false);
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    juce::PNGImageFormat{}.writeImageToStream(image, stream);
}

juce::Component& childNamed(const juce::Component& panel, const juce::String& name) {
    for (auto* child : panel.getChildren()) {
        const auto* button = dynamic_cast<juce::Button*>(child);
        if (child->getTitle() == name || (button != nullptr && button->getButtonText() == name)) {
            return *child;
        }
    }
    throw std::runtime_error{"There is no control named " + name.toStdString()};
}

void click(const juce::Component& panel, const juce::String& name) {
    auto& button = dynamic_cast<juce::Button&>(childNamed(panel, name));
    REQUIRE(button.isEnabled());
    if (button.getClickingTogglesState()) {
        button.setToggleState(!button.getToggleState(), juce::dontSendNotification);
    }
    button.onClick();
}

struct Fixture {
    Fixture() {
        panel.setLookAndFeel(&lookAndFeel);
        panel.setSize(panelWidth, panelHeight);
    }

    ~Fixture() { panel.setLookAndFeel(nullptr); }

    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;
    Fixture(Fixture&&) = delete;
    Fixture& operator=(Fixture&&) = delete;

    void openTone(const juce::String& name) {
        const auto file = toFile(folder.path()).getChildFile(name);
        const auto tone = trackTone(440.0, 8000.0, 200.0);
        writeTrack(file, 8000.0, tone, tone, 16);
        player.open(file);
        for (int i = 0; i < 10000 && player.status().file != file; ++i) {
            juce::Thread::sleep(1);
        }
        panel.update();
    }

    TemporaryFolder folder;
    valtor::ui::ValtorLookAndFeel lookAndFeel;
    BackingTrackPlayer player;
    BackingTrackPanel panel{player};
};

} // namespace

TEST_CASE("The backing track panel fits and explains itself without a file", "[app][backing]") {
    Fixture fixture;

    fixture.panel.update();

    CHECK_FALSE(childNamed(fixture.panel, "Play").isEnabled());
    CHECK(childNamed(fixture.panel, "Open file").isEnabled());
    for (const auto* child : fixture.panel.getChildren()) {
        CHECK(fixture.panel.getLocalBounds().contains(child->getBounds()));
        CHECK_FALSE(child->getBounds().isEmpty());
    }
    saveForReview(fixture.panel, "backing-track-empty");
}

TEST_CASE("The backing track panel sets a loop while listening", "[app][backing]") {
    Fixture fixture;
    fixture.openTone("Blues in A, 90 bpm (without guitar).wav");

    fixture.player.seek(62.5);
    click(fixture.panel, "Loop from");
    fixture.player.seek(125.0);
    click(fixture.panel, "Loop to");
    fixture.player.seek(80.0);
    click(fixture.panel, "Play");

    const auto state = fixture.player.state();
    CHECK(state.isLooping);
    CHECK_THAT(state.loopStartSeconds, WithinAbs(62.5, 0.01));
    CHECK_THAT(state.loopEndSeconds.value_or(0.0), WithinAbs(125.0, 0.01));
    CHECK(fixture.player.isPlaying());
    CHECK(childNamed(fixture.panel, "Pause").isEnabled());
    saveForReview(fixture.panel, "backing-track-loop");
    click(fixture.panel, "Loop");
    CHECK_FALSE(fixture.player.state().isLooping);
}

TEST_CASE(
    "The backing track panel changes speed and pitch and brings both back", "[app][backing]"
) {
    Fixture fixture;
    fixture.openTone("a.wav");
    auto& speed = childNamed(fixture.panel, "Speed");
    auto& pitch = childNamed(fixture.panel, "Pitch");
    CHECK_FALSE(childNamed(fixture.panel, "Normal").isEnabled());

    for (int i = 0; i < 25; ++i) {
        speed.keyPressed(juce::KeyPress{juce::KeyPress::leftKey});
    }
    pitch.keyPressed(juce::KeyPress{juce::KeyPress::rightKey});
    pitch.keyPressed(juce::KeyPress{juce::KeyPress::rightKey});

    CHECK(fixture.player.state().tuning == TrackTuning{.speedPercent = 75, .semitones = 2});
    saveForReview(fixture.panel, "backing-track-slower");
    click(fixture.panel, "Normal");
    CHECK(fixture.player.state().tuning.isNormal());
    CHECK_FALSE(childNamed(fixture.panel, "Normal").isEnabled());
}

TEST_CASE("The arrow keys move through the backing track", "[app][backing]") {
    Fixture fixture;
    fixture.openTone("a.wav");
    auto& position = childNamed(fixture.panel, "Position in the track");
    auto& loopEnd = childNamed(fixture.panel, "End of the loop");

    position.keyPressed(juce::KeyPress{juce::KeyPress::rightKey});
    const double after = fixture.player.state().positionSeconds;
    loopEnd.keyPressed(juce::KeyPress{juce::KeyPress::leftKey});

    CHECK(after > 0.5);
    CHECK_THAT(fixture.player.state().loopEndSeconds.value_or(0.0), WithinAbs(199.95, 0.001));
}

TEST_CASE("The backing track panel says when the sound is off or a file is bad", "[app][backing]") {
    Fixture fixture;
    fixture.openTone("a.wav");
    const auto message = [&] {
        for (const auto* child : fixture.panel.getChildren()) {
            if (const auto* label = dynamic_cast<const juce::Label*>(child)) {
                return label->getText(); // The first label is the message.
            }
        }
        return juce::String{};
    };

    fixture.player.setPlaying(true);
    for (int i = 0; i < 20; ++i) {
        fixture.panel.update();
    }
    CHECK(message().contains("Sound on"));

    fixture.player.open(toFile(fixture.folder.path()).getChildFile("missing.mp3"));
    for (int i = 0; i < 10000 && fixture.player.status().opening != juce::File{}; ++i) {
        juce::Thread::sleep(1);
    }
    fixture.panel.update();
    CHECK(message().contains("missing.mp3"));
    saveForReview(fixture.panel, "backing-track-missing");
}

TEST_CASE("Times are shown and understood in minutes", "[app][backing]") {
    CHECK(timeText(65.3, true) == "1:05.30");
    CHECK(timeText(59.999, true) == "1:00.00");
    CHECK(timeText(59.999, false) == "0:59");
    CHECK(timeText(-1.0, false) == "0:00");
    CHECK_THAT(secondsFromText("1:05.3"), WithinAbs(65.3, 1e-9));
    CHECK_THAT(secondsFromText("7,5"), WithinAbs(7.5, 1e-9));
    CHECK(secondsFromText("nonsense") == 0.0);
}
