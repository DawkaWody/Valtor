#include "plugin/ValtorProcessor.h"
#include "standalone/practice/PracticePanel.h"
#include "tests/support/PracticeRig.h"
#include "tests/support/TemporaryFolder.h"
#include "ui/theme/Colours.h"
#include "ui/theme/ValtorLookAndFeel.h"

#include <catch2/catch_test_macros.hpp>

using valtor::plugin::ValtorProcessor;
using valtor::standalone::LooperState;
using valtor::standalone::PracticePanel;
using valtor::tests::PracticeRig;

namespace {

constexpr int narrowestWidth = 628;
constexpr int panelHeight = 150;

struct PanelFixture {
    PanelFixture() { processor.rigHistory().reset(processor.rigController().snapshot()); }

    std::unique_ptr<PracticePanel> open() {
        return std::make_unique<PracticePanel>(valtor::standalone::PracticeServices{
            .metronome = tools.metronome,
            .looper = tools.looper,
            .settings = settings,
            .rig = processor.rigController(),
            .history = processor.rigHistory(),
            .audition = processor.variationAudition(),
        });
    }

    /// Lets time pass in the tools and shows the result.
    void run(PracticePanel& panel, int numSamples = 64) {
        tools.playSilence(numSamples);
        panel.update();
    }

    valtor::tests::TemporaryFolder folder;
    juce::PropertiesFile settings{
        juce::File{folder.path().string()}.getChildFile("test.settings"),
        juce::PropertiesFile::Options{}
    };
    ValtorProcessor processor;
    PracticeRig tools;
};

juce::KeyPress letter(char character) {
    return {
        static_cast<int>(
            juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(character))
        ),
        0,
        static_cast<juce::juce_wchar>(character)
    };
}

template <typename Control>
Control& controlTitled(juce::Component& panel, const juce::String& title) {
    for (auto* child : panel.getChildren()) {
        auto* control = dynamic_cast<Control*>(child);
        if (control != nullptr && control->getTitle() == title) {
            return *control;
        }
    }
    throw std::runtime_error{"No such control"};
}

void saveForReview(PracticePanel& panel, const juce::String& name) {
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

} // namespace

TEST_CASE("PracticePanel controls the tools with single keys", "[app][practice]") {
    PanelFixture fixture;
    const auto panel = fixture.open();
    fixture.run(*panel);

    CHECK(panel->keyPressed(letter('m')));
    CHECK(fixture.tools.metronome.isOn());
    CHECK(panel->keyPressed(letter('l')));
    fixture.run(*panel, 9600);
    CHECK(fixture.tools.looper.state() == LooperState::recording);
    CHECK(panel->keyPressed(letter('l')));
    fixture.run(*panel, 9600);
    CHECK(fixture.tools.looper.state() == LooperState::playing);
    CHECK(panel->keyPressed(letter('k')));
    fixture.run(*panel, 9600);
    CHECK(fixture.tools.looper.state() == LooperState::stopped);
    CHECK(panel->keyPressed(letter('x')));
    fixture.run(*panel);
    CHECK(fixture.tools.looper.state() == LooperState::empty);
    CHECK(panel->keyPressed(letter('u')));
    fixture.run(*panel);
    CHECK(fixture.tools.looper.state() == LooperState::stopped);
}

TEST_CASE("PracticePanel leaves other keys alone", "[app][practice]") {
    PanelFixture fixture;
    const auto panel = fixture.open();
    const auto ctrl = juce::ModifierKeys::commandModifier;

    CHECK_FALSE(panel->keyPressed(letter('1')));
    CHECK_FALSE(panel->keyPressed(juce::KeyPress{'z', ctrl, 0}));
    CHECK_FALSE(panel->keyPressed(juce::KeyPress{'m', ctrl, 0}));
    CHECK_FALSE(panel->keyPressed(juce::KeyPress{juce::KeyPress::returnKey}));
    CHECK_FALSE(fixture.tools.metronome.isOn());
}

TEST_CASE("Text fields keep the letters that are shortcuts", "[app][practice]") {
    juce::TextEditor field;

    for (const char character : {'m', 't', 'l', 'k', 'u', 'x'}) {
        CHECK(field.keyPressed(letter(character))); // So no parent gets the key.
    }
    CHECK(field.getText() == "mtlkux");
}

TEST_CASE("PracticePanel doesn't save up looper commands without sound", "[app][practice]") {
    PanelFixture fixture;
    const auto panel = fixture.open();

    panel->keyPressed(letter('l'));
    fixture.run(*panel);

    CHECK(fixture.tools.looper.state() == LooperState::empty);
}

TEST_CASE("PracticePanel remembers tempo and volumes", "[app][practice]") {
    PanelFixture fixture;
    {
        const auto panel = fixture.open();
        controlTitled<juce::Slider>(*panel, "Tempo").setValue(87.0, juce::sendNotificationSync);
        controlTitled<juce::Slider>(*panel, "Volume of the loop")
            .setValue(-9.0, juce::sendNotificationSync);
        controlTitled<juce::ComboBox>(*panel, "Beats per bar")
            .setSelectedId(7, juce::sendNotificationSync);
    }
    fixture.tools.metronome.setTempo(200.0);
    fixture.tools.metronome.setBeatsPerBar(2);

    const auto panel = fixture.open();

    CHECK(fixture.tools.metronome.tempo() == 87.0);
    CHECK(fixture.tools.metronome.beatsPerBar() == 7);
    CHECK(controlTitled<juce::Slider>(*panel, "Volume of the loop").getValue() == -9.0);
}

TEST_CASE("PracticePanel replaces damaged settings", "[app][practice]") {
    PanelFixture fixture;
    fixture.settings.setValue("metronomeTempo", "nan");
    fixture.settings.setValue("metronomeBeats", "-4");
    fixture.settings.setValue("looperStart", "77");

    const auto panel = fixture.open();

    CHECK(fixture.tools.metronome.tempo() == valtor::standalone::Metronome::defaultTempo);
    CHECK(fixture.tools.metronome.beatsPerBar() == 4);
    CHECK(controlTitled<juce::ComboBox>(*panel, "Start of the loop").getText() == "At once");
}

TEST_CASE("PracticePanel sets delays in one undoable step", "[app][practice]") {
    PanelFixture fixture;
    auto& rig = fixture.processor.rigController();
    rig.addUnit("delay.digital", 0);
    fixture.processor.rigHistory().record(rig.snapshot());
    const auto before = rig.snapshot();
    const auto panel = fixture.open();
    controlTitled<juce::Slider>(*panel, "Tempo").setValue(120.0, juce::sendNotificationSync);

    controlTitled<juce::TextButton>(*panel, "Set delays to eighth notes").onClick();

    CHECK(std::abs(rig.units().front().parameters.front() - 250.0F) < 0.01F);
    CHECK(fixture.processor.rigHistory().undo() == before);
}

TEST_CASE("PracticePanel keeps variations out of the undo history", "[app][practice]") {
    PanelFixture fixture;
    auto& rig = fixture.processor.rigController();
    rig.addUnit("delay.digital", 0);
    const auto delay = rig.units().front();
    constexpr int tone = 2;
    const float before = delay.parameters[tone];
    fixture.processor.variationAudition().listenTo({
        .scene = 0,
        .changes = {{
            .unit = delay.instanceId,
            .control = tone,
            .knob = &delay.description->parameters[tone],
            .before = before,
            .after = 1000.0F,
        }},
    });
    const auto panel = fixture.open();

    controlTitled<juce::TextButton>(*panel, "Set delays to eighth notes").onClick();

    CHECK(rig.units().front().parameters[tone] == before);
}

TEST_CASE("PracticePanel draws all states at the smallest width", "[app][practice]") {
    using Command = valtor::standalone::Looper::Command;
    PanelFixture fixture;
    valtor::ui::ValtorLookAndFeel lookAndFeel;
    const auto panel = fixture.open();
    panel->setLookAndFeel(&lookAndFeel);
    panel->setSize(narrowestWidth, panelHeight);
    saveForReview(*panel, "practise-no-sound");

    controlTitled<juce::ComboBox>(*panel, "Beats per bar")
        .setSelectedId(12, juce::sendNotificationSync);
    controlTitled<juce::ComboBox>(*panel, "Start of the loop")
        .setSelectedId(3, juce::sendNotificationSync);
    fixture.run(*panel);
    saveForReview(*panel, "practise-empty");
    fixture.tools.looper.send(Command::next);
    fixture.run(*panel, 100000);
    saveForReview(*panel, "practise-count-in");
    fixture.run(*panel, 24 * 28800);
    saveForReview(*panel, "practise-recording");
    fixture.tools.looper.send(Command::next);
    fixture.run(*panel, 4800);
    fixture.tools.looper.send(Command::next);
    fixture.tools.metronome.setOn(true);
    fixture.run(*panel, 48000);
    CHECK(fixture.tools.looper.state() == LooperState::overdubbing);
    saveForReview(*panel, "practise-overdubbing");

    for (const auto* child : panel->getChildren()) {
        CHECK(panel->getLocalBounds().contains(child->getBounds()));
    }
    panel->setLookAndFeel(nullptr);
}

TEST_CASE("PracticePanel shows and remembers the tempo of an opened session", "[app][practice]") {
    PanelFixture fixture;
    const auto panel = fixture.open();

    fixture.tools.metronome.setTempo(92.0);
    fixture.run(*panel);

    CHECK(controlTitled<juce::Slider>(*panel, "Tempo").getValue() == 92.0);
    CHECK(fixture.settings.getIntValue("metronomeTempo") == 92);
}
