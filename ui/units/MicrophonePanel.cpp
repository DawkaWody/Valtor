#include "ui/units/MicrophonePanel.h"

#include "engine/cab/MicrophoneParameters.h"
#include "engine/core/ParameterPosition.h"
#include "ui/units/CategoryStyle.h"
#include "ui/units/KnobMenu.h"

#include <algorithm>
#include <utility>

namespace valtor::ui {

namespace {

namespace microphone_ids = engine::microphone_ids;

constexpr int gap = 8;
constexpr int rowHeight = 24;
constexpr int rowGap = 4;
constexpr int pageButtonWidth = 68;
constexpr int switchColumnWidth = 118;
constexpr int onButtonWidth = 50;
constexpr int smallestPictureWidth = 196;
constexpr int largestPictureWidth = 380;
constexpr double pictureShare = 0.4;
constexpr int widestKnob = 104;
constexpr int highestKnob = 128;
constexpr int lowestDial = 96;
constexpr float switchedOnFrom = 0.5F;

/// The position of a parameter in a unit, or -1.
int indexOf(const engine::UnitDescription& unit, std::string_view id) {
    const auto match = std::ranges::find(unit.parameters, id, &engine::ParameterDescription::id);
    return match == unit.parameters.end() ? -1 : static_cast<int>(match - unit.parameters.begin());
}

/// The text of a control, with the slot by which a DAW moves it.
juce::String withSlot(const juce::String& text, int slot) {
    return slot < 0 ? text : text + " [" + juce::String{slot + 1} + "]";
}

} // namespace

bool MicrophonePanel::canShow(const model::UnitInfo& unit) {
    const bool usesFile = !unit.file.empty() && !unit.isFileMissing;
    return !usesFile && indexOf(*unit.description, microphone_ids::linedUp) >= 0;
}

MicrophonePanel::MicrophonePanel(
    ParameterEdits parameterEdits, const model::UnitInfo& unit, juce::Colour colour
)
    : edits(std::move(parameterEdits))
    , speaker(colour) {
    addAndMakeVisible(speaker);
    const std::array names{TRANS("Mic 1"), TRANS("Mic 2"), TRANS("Cabinet")};
    for (std::size_t i = 0; i < pageButtons.size(); ++i) {
        auto& button = pageButtons.at(i);
        button.setButtonText(names.at(i));
        button.onClick = [this, i] { showPage(static_cast<Page>(i)); };
        addAndMakeVisible(button);
    }
    for (int i = 0; i < SpeakerView::numMicrophones; ++i) {
        addMicrophone(i, unit, colour);
    }
    addCabinetKnobs(unit, colour);
    linedUp = indexOf(*unit.description, microphone_ids::linedUp);
    setUpSwitch(linedUpButton, linedUp, TRANS("Line up"));
    linedUpButton.setTooltip(
        TRANS("Both microphones hear the speaker at the same moment, whatever their distance")
    );
    connectSpeakerView();
    setValues(unit.parameters);
    setModulation(unit.modulation);
    showPage(Page::microphone1);
}

void MicrophonePanel::addMicrophone(int number, const model::UnitInfo& unit, juce::Colour colour) {
    const auto& ids = microphone_ids::microphones.at(static_cast<std::size_t>(number));
    const auto& description = *unit.description;
    auto& target = microphone(number);
    target.on = indexOf(description, ids.on);
    target.kind = indexOf(description, ids.kind);
    target.position = indexOf(description, ids.position);
    target.distance = indexOf(description, ids.distance);
    target.polarity = indexOf(description, ids.polarity);

    setUpSwitch(target.onButton, target.on, TRANS("On"));
    setUpSwitch(target.polarityButton, target.polarity, TRANS("Invert"));
    target.polarityButton.setTooltip(TRANS("Turns the sound's polarity upside down"));
    setUpKindMenu(target.kindMenu, target.kind);
    target.knobs.push_back(makeKnob(target.position, TRANS("Position"), colour));
    target.knobs.push_back(makeKnob(target.distance, TRANS("Distance"), colour));
    target.knobs.push_back(makeKnob(indexOf(description, ids.level), TRANS("Level"), colour));
    target.knobs.push_back(makeKnob(indexOf(description, ids.pan), TRANS("Pan"), colour));
}

void MicrophonePanel::addCabinetKnobs(const model::UnitInfo& unit, juce::Colour colour) {
    const auto parameters = unit.description->parameters;
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        if (!microphone_ids::isMicrophoneId(parameters[i].id)) {
            cabinetKnobs.push_back(
                makeKnob(static_cast<int>(i), translated(parameters[i].name), colour)
            );
        }
    }
}

MicrophonePanel::Knob
MicrophonePanel::makeKnob(int index, const juce::String& shortName, juce::Colour colour) {
    auto knob = std::make_unique<ParameterKnob>(edits.description(index), colour);
    knob->setLabel(shortName);
    knob->setAutomationSlot(edits.automationSlot(index));
    knob->onEditStarted = [this, index] { edits.begin(index); };
    knob->onValueChange = [this, index](float value) { edits.change(index, value); };
    knob->onEditFinished = [this, index] { edits.end(index); };
    connectKnobMenu(*knob, edits, index);
    addChildComponent(*knob);
    return {.index = index, .component = std::move(knob)};
}

void MicrophonePanel::setUpSwitch(juce::ToggleButton& button, int index, const juce::String& text) {
    button.setTitle(translated(edits.description(index).name));
    button.setButtonText(withSlot(text, edits.automationSlot(index)));
    button.onClick = [this, &button, index] {
        edits.set(index, button.getToggleState() ? 1.0F : 0.0F);
    };
    addAndMakeVisible(button);
}

void MicrophonePanel::setUpKindMenu(juce::ComboBox& menu, int index) {
    const auto& description = edits.description(index);
    menu.setTitle(translated(description.name));
    menu.setTooltip(withSlot(menu.getTitle(), edits.automationSlot(index)));
    for (const auto& choice : description.choices) {
        menu.addItem(translated(choice), menu.getNumItems() + 1); // JUCE ids start at 1.
    }
    menu.onChange = [this, &menu, index] {
        edits.set(index, static_cast<float>(menu.getSelectedItemIndex()));
    };
    addAndMakeVisible(menu);
}

void MicrophonePanel::connectSpeakerView() {
    speaker.onSelected = [this](int number) {
        showPage(number == 0 ? Page::microphone1 : Page::microphone2);
    };
    speaker.onMoveStarted = [this](int number) {
        edits.begin(microphone(number).position);
        edits.begin(microphone(number).distance);
    };
    speaker.onMoved = [this](int number, SpeakerView::Place place) {
        const auto& moved = microphone(number);
        const std::array positions{place.position, place.distance};
        for (std::size_t i = 0; i < positions.size(); ++i) {
            const auto& knob = moved.knobs.at(i);
            const float value =
                engine::valueAtPosition(edits.description(knob.index), positions.at(i));
            edits.change(knob.index, value);
            knob.component->setValue(value);
        }
    };
    speaker.onMoveFinished = [this](int number) {
        edits.end(microphone(number).position);
        edits.end(microphone(number).distance);
    };
}

void MicrophonePanel::setValues(std::span<const float> values) {
    const auto valueOf = [values](int index) { return values[static_cast<std::size_t>(index)]; };
    const auto update = [&valueOf](const std::vector<Knob>& knobs) {
        for (const auto& knob : knobs) {
            if (!knob.component->isBeingDragged()) {
                knob.component->setValue(valueOf(knob.index));
            }
        }
    };
    const auto positionOf = [this, &valueOf](int index) {
        return engine::positionOfValue(edits.description(index), valueOf(index));
    };

    for (int i = 0; i < SpeakerView::numMicrophones; ++i) {
        auto& target = microphone(i);
        const bool isOn = valueOf(target.on) >= switchedOnFrom;
        target.onButton.setToggleState(isOn, juce::dontSendNotification);
        target.polarityButton.setToggleState(
            valueOf(target.polarity) >= switchedOnFrom, juce::dontSendNotification
        );
        target.kindMenu.setSelectedItemIndex(
            juce::roundToInt(valueOf(target.kind)), juce::dontSendNotification
        );
        update(target.knobs);
        speaker.setMicrophone(
            i,
            {.position = positionOf(target.position), .distance = positionOf(target.distance)},
            isOn
        );
    }
    update(cabinetKnobs);
    linedUpButton.setToggleState(valueOf(linedUp) >= switchedOnFrom, juce::dontSendNotification);
}

void MicrophonePanel::setModulation(std::span<const model::KnobModulation> modulation) {
    const auto update = [modulation](const std::vector<Knob>& knobs) {
        for (const auto& knob : knobs) {
            knob.component->setModulation(modulation[static_cast<std::size_t>(knob.index)]);
        }
    };
    for (const auto& target : microphones) {
        update(target.knobs);
    }
    update(cabinetKnobs);
}

void MicrophonePanel::showPage(Page newPage) {
    shownPage = newPage;
    const auto shownNumber = static_cast<int>(newPage);
    for (std::size_t i = 0; i < pageButtons.size(); ++i) {
        pageButtons.at(i).setToggleState(
            static_cast<int>(i) == shownNumber, juce::dontSendNotification
        );
    }
    for (int i = 0; i < SpeakerView::numMicrophones; ++i) {
        const bool isShown = i == shownNumber;
        auto& target = microphone(i);
        target.onButton.setVisible(isShown);
        target.polarityButton.setVisible(isShown);
        target.kindMenu.setVisible(isShown);
        for (const auto& knob : target.knobs) {
            knob.component->setVisible(isShown);
        }
    }
    for (const auto& knob : cabinetKnobs) {
        knob.component->setVisible(newPage == Page::cabinet);
    }
    speaker.select(shownNumber);
}

void MicrophonePanel::resized() {
    auto area = getLocalBounds();
    speaker.setBounds(area.removeFromLeft(
        juce::jlimit(
            smallestPictureWidth,
            largestPictureWidth,
            juce::roundToInt(area.getWidth() * pictureShare) - gap
        )
    ));
    area.removeFromLeft(gap);

    auto pageRow = area.removeFromTop(rowHeight);
    for (auto& button : pageButtons) {
        button.setBounds(pageRow.removeFromLeft(pageButtonWidth));
        pageRow.removeFromLeft(rowGap);
    }
    linedUpButton.setBounds(pageRow.withTrimmedLeft(gap));
    area.removeFromTop(rowGap);

    layOutKnobs(cabinetKnobs, area);
    auto switches = area.removeFromLeft(switchColumnWidth);
    switches = switches.withSizeKeepingCentre(switches.getWidth(), 2 * rowHeight + rowGap);
    auto buttonRow = switches.removeFromTop(rowHeight);
    const auto onArea = buttonRow.removeFromLeft(onButtonWidth);
    switches.removeFromTop(rowGap);
    area.removeFromLeft(gap);
    for (auto& target : microphones) {
        target.onButton.setBounds(onArea);
        target.polarityButton.setBounds(buttonRow);
        target.kindMenu.setBounds(switches);
        layOutKnobs(target.knobs, area);
    }
}

/// Puts knobs side by side.
void MicrophonePanel::layOutKnobs(const std::vector<Knob>& knobs, juce::Rectangle<int> area) {
    const int number = static_cast<int>(knobs.size());
    const int width = juce::jmin(widestKnob, area.getWidth() / juce::jmax(1, number));
    auto row =
        area.withSizeKeepingCentre(width * number, juce::jmin(highestKnob, area.getHeight()));
    for (const auto& knob : knobs) {
        knob.component->setCompact(row.getHeight() < lowestDial);
        knob.component->setBounds(row.removeFromLeft(width));
    }
}

} // namespace valtor::ui
