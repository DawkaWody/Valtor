#include "engine/units/cabinet/OpenBackCabinetUnit.h"
#include "model/history/RigHistory.h"
#include "plugin/AutomationParameter.h"
#include "tests/support/TemporaryFolder.h"
#include "tests/support/WavBuilder.h"
#include "ui/theme/ValtorLookAndFeel.h"
#include "ui/units/MicrophonePanel.h"
#include "ui/units/UnitEditor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>

using Catch::Matchers::WithinAbs;
using valtor::engine::OpenBackCabinetUnit;
using namespace valtor;

namespace {

using Control = OpenBackCabinetUnit::MicrophoneControl;

class RecordingHost final : public ui::AutomationHost {
public:
    void beginMove(int slot) override { events.add("begin " + juce::String{slot}); }

    void move(int slot, float position) override {
        events.add("move " + juce::String{slot} + " " + juce::String{position, 2});
    }

    void endMove(int slot) override { events.add("end " + juce::String{slot}); }

    juce::StringArray events;
};

/// A unit editor at its smallest size that shows a cabinet.
struct CabinetEditor {
    CabinetEditor() {
        id = rig.addUnit("cabinet.openBack1x12", 0).value();
        editor.setLookAndFeel(&lookAndFeel);
        editor.onEdited = [this] {
            ++finishedEdits;
            history.record(rig.snapshot());
        };
        history.reset(rig.snapshot());
        editor.setSize(616, 230);
        show();
    }

    ~CabinetEditor() { editor.setLookAndFeel(nullptr); }

    CabinetEditor(const CabinetEditor&) = delete;
    CabinetEditor& operator=(const CabinetEditor&) = delete;
    CabinetEditor(CabinetEditor&&) = delete;
    CabinetEditor& operator=(CabinetEditor&&) = delete;

    void show() { editor.show(rig.units().front()); }

    [[nodiscard]] ui::MicrophonePanel* panel() const {
        for (auto* child : editor.getChildren()) {
            if (auto* result = dynamic_cast<ui::MicrophonePanel*>(child)) {
                return result;
            }
        }
        return nullptr;
    }

    /// The picture of a microphone, found the way a screen reader does.
    [[nodiscard]] juce::Component& marker(int number) const {
        for (auto* child : panel()->speakerView().getChildren()) {
            if (child->getTitle() == "Microphone " + juce::String{number}) {
                return *child;
            }
        }
        throw std::runtime_error{"No such microphone"};
    }

    [[nodiscard]] float value(int microphone, Control control) const {
        const auto index = OpenBackCabinetUnit::microphoneParameter(microphone, control);
        return rig.units().front().parameters.at(static_cast<std::size_t>(index));
    }

    void saveForReview(const juce::String& name) {
        const auto folder = juce::SystemStats::getEnvironmentVariable("VALTOR_SNAPSHOT_DIR", {});
        if (folder.isEmpty()) {
            return;
        }
        const auto file = juce::File{folder}.getChildFile(name + ".png");
        file.deleteFile();
        juce::FileOutputStream stream{file};
        REQUIRE(stream.openedOk());
        juce::PNGImageFormat{}.writeImageToStream(
            editor.createComponentSnapshot(editor.getLocalBounds(), true, 2.0F), stream
        );
    }

    ui::ValtorLookAndFeel lookAndFeel;
    engine::RigPlayer player;
    model::RigController rig{player};
    RecordingHost host;
    ui::UnitEditor editor{rig, &host};
    model::InstanceId id = 0;
    model::RigHistory history;
    int finishedEdits = 0;
};

juce::MouseEvent mouseAt(juce::Component& component, juce::Point<int> point) {
    const auto position = point.toFloat();
    const auto now = juce::Time::getCurrentTime();
    return {
        juce::Desktop::getInstance().getMainMouseSource(),
        position,
        juce::ModifierKeys::leftButtonModifier,
        juce::MouseInputSource::defaultPressure,
        juce::MouseInputSource::defaultOrientation,
        juce::MouseInputSource::defaultRotation,
        juce::MouseInputSource::defaultTiltX,
        juce::MouseInputSource::defaultTiltY,
        &component,
        &component,
        now,
        position,
        now,
        1,
        true
    };
}

} // namespace

TEST_CASE("Every microphone control fits at the smallest size", "[app][microphones]") {
    using Page = ui::MicrophonePanel::Page;
    const auto page = GENERATE(Page::microphone1, Page::microphone2, Page::cabinet);
    const juce::Point<int> size = GENERATE(juce::Point<int>{616, 230}, juce::Point<int>{896, 310});
    CabinetEditor cabinet;
    cabinet.editor.setSize(size.x, size.y);
    auto& panel = *cabinet.panel();

    panel.showPage(page);
    cabinet.saveForReview(
        "microphones-" + juce::String{static_cast<int>(page)} + "-" + juce::String{size.x}
    );

    juce::Array<juce::Component*> shown;
    for (auto* child : panel.getChildren()) {
        if (child->isVisible()) {
            CAPTURE(child->getTitle().toStdString(), child->getBounds().toString().toStdString());
            CHECK(panel.getLocalBounds().contains(child->getBounds()));
            CHECK_FALSE(child->getBounds().isEmpty());
            for (const auto* other : shown) {
                CHECK_FALSE(child->getBounds().intersects(other->getBounds()));
            }
            shown.add(child);
        }
    }
}

TEST_CASE("Dragging a microphone moves it", "[app][microphones]") {
    const CabinetEditor cabinet;
    auto& marker = cabinet.marker(1);
    const auto grabbed = marker.getLocalBounds().getCentre().translated(3, 2);

    marker.mouseDown(mouseAt(marker, grabbed));
    marker.mouseDrag(mouseAt(marker, grabbed.translated(500, -500)));
    const int editsDuringDrag = cabinet.finishedEdits;
    marker.mouseUp(mouseAt(marker, grabbed));

    CHECK_THAT(cabinet.value(0, Control::position), WithinAbs(100.0, 1e-3));
    CHECK_THAT(cabinet.value(0, Control::distance), WithinAbs(30.0, 1e-3));
    CHECK(editsDuringDrag == 0);
    CHECK(cabinet.finishedEdits > 0);
}

TEST_CASE("One undo step puts a dragged microphone back", "[app][microphones]") {
    CabinetEditor cabinet;
    auto& marker = cabinet.marker(1);
    const auto grabbed = marker.getLocalBounds().getCentre();
    marker.mouseDown(mouseAt(marker, grabbed));
    marker.mouseDrag(mouseAt(marker, grabbed.translated(10, -10)));
    marker.mouseDrag(mouseAt(marker, grabbed.translated(60, -30)));
    marker.mouseUp(mouseAt(marker, grabbed));

    const auto previous = cabinet.history.undo();
    REQUIRE(previous.has_value());
    cabinet.rig.restoreSnapshot(*previous);

    CHECK(cabinet.value(0, Control::position) == 40.0F);
    CHECK(cabinet.value(0, Control::distance) == 2.5F);
    CHECK_FALSE(cabinet.history.canUndo());
}

TEST_CASE("Clicking a microphone doesn't move it", "[app][microphones]") {
    const CabinetEditor cabinet;
    auto& marker = cabinet.marker(2);
    const float before = cabinet.value(1, Control::position);
    const auto grabbed = marker.getLocalBounds().getCentre();

    marker.mouseDown(mouseAt(marker, grabbed));
    marker.mouseUp(mouseAt(marker, grabbed));

    CHECK(cabinet.value(1, Control::position) == before);
    CHECK(cabinet.panel()->page() == ui::MicrophonePanel::Page::microphone2);
}

TEST_CASE("Arrow keys move a microphone", "[app][microphones]") {
    const CabinetEditor cabinet;
    auto& marker = cabinet.marker(1);
    const juce::KeyPress largeUp{juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0};

    CHECK(marker.getWantsKeyboardFocus());
    CHECK(marker.keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK_THAT(cabinet.value(0, Control::position), WithinAbs(38.0, 1e-3));
    CHECK(marker.keyPressed(largeUp));
    CHECK_THAT(cabinet.value(0, Control::position), WithinAbs(48.0, 1e-3));
    CHECK(marker.keyPressed(juce::KeyPress{juce::KeyPress::leftKey}));
    CHECK(cabinet.value(0, Control::distance) < 2.5F);
    CHECK_FALSE(marker.keyPressed(juce::KeyPress{juce::KeyPress::escapeKey}));
}

TEST_CASE("Moving an automated microphone tells the DAW", "[app][microphones]") {
    CabinetEditor cabinet;
    const int position = OpenBackCabinetUnit::microphoneParameter(0, Control::position);
    cabinet.editor.toggleAutomation(position);
    cabinet.show();

    cabinet.marker(1).keyPressed(juce::KeyPress{juce::KeyPress::upKey});

    CHECK(cabinet.host.events == juce::StringArray{"begin 0", "move 0 0.42", "end 0"});
}

TEST_CASE("The picture follows a microphone moved by the DAW", "[app][microphones]") {
    CabinetEditor cabinet;
    const auto before = cabinet.marker(1).getPosition();

    cabinet.rig.setParameter(
        cabinet.id, OpenBackCabinetUnit::microphoneParameter(0, Control::position), 90.0F
    );
    cabinet.editor.updateValues(cabinet.rig.units().front());

    CHECK(cabinet.marker(1).getY() < before.y);
    CHECK(cabinet.marker(1).getX() == before.x);
}

TEST_CASE("The microphone page stays open when the unit is shown again", "[app][microphones]") {
    CabinetEditor cabinet;
    cabinet.panel()->showPage(ui::MicrophonePanel::Page::cabinet);

    cabinet.show();

    CHECK(cabinet.panel()->page() == ui::MicrophonePanel::Page::cabinet);
}

TEST_CASE("A cabinet with a user's file shows no microphones", "[app][microphones]") {
    const tests::TemporaryFolder folder;
    const auto file = folder.path() / "response.wav";
    tests::WavBuilder{}.format({}).floatData(std::array{0.0F, -0.5F, 0.2F}).writeTo(file);
    CabinetEditor cabinet;

    REQUIRE(cabinet.rig.loadFile(cabinet.id, file));
    cabinet.show();

    int knobs = 0;
    for (const auto* child : cabinet.editor.getChildren()) {
        knobs += dynamic_cast<const ui::ParameterKnob*>(child) != nullptr ? 1 : 0;
    }
    CHECK(cabinet.panel() == nullptr);
    CHECK(knobs == 3);
    cabinet.rig.clearFile(cabinet.id);
    cabinet.show();
    CHECK(cabinet.panel() != nullptr);
}

TEST_CASE("A DAW sees the names of a microphone's types", "[app][microphones]") {
    const auto parameters = OpenBackCabinetUnit::staticDescription().parameters;
    const auto index = OpenBackCabinetUnit::microphoneParameter(0, Control::kind);
    plugin::AutomationParameter slot{0};

    slot.setTarget({{.name = "Type", .parameter = &parameters[static_cast<std::size_t>(index)]}});

    CHECK(slot.getText(0.0F, 0) == "Dynamic");
    CHECK(slot.getText(0.6F, 0) == "Ribbon");
    CHECK(slot.getText(1.0F, 0) == "Condenser");
    CHECK_THAT(slot.getValueForText("ribbon"), WithinAbs(0.5, 1e-6));
}
