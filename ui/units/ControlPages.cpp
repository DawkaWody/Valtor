#include "ui/units/ControlPages.h"

#include "ui/units/KnobMenu.h"

#include <algorithm>
#include <utility>

namespace valtor::ui {

namespace {

constexpr int pageRowHeight = 24;
constexpr int pageButtonWidth = 110;
constexpr int gap = 4;
constexpr int knobWidth = 104;
/// Used where wider knobs would need another row that has no room.
constexpr int narrowKnobWidth = 80;
constexpr int knobHeight = 128;
constexpr int lowestComfortableKnob = 90;
constexpr int componentWidth = 140;
constexpr int widestComponent = 200;
constexpr int componentHeight = 48;

int rowsFor(int numControls, int width, int controlWidth) {
    const int perRow = juce::jmax(1, width / controlWidth);
    return (numControls + perRow - 1) / perRow;
}

} // namespace

ControlPages::ControlPages(
    ParameterEdits parameterEdits,
    const model::UnitInfo& unit,
    std::span<const int> shownParameters,
    juce::Colour colour
)
    : edits(std::move(parameterEdits)) {
    const auto isComponent = [this](int index) {
        return edits.description(index).group == engine::ParameterGroup::components;
    };
    // A single component fits beside the knobs.
    hasComponentPage = std::ranges::count_if(shownParameters, isComponent) > 1;

    frontPanelButton.setButtonText(TRANS("Front panel"));
    frontPanelButton.onClick = [this] { showPage(Page::frontPanel); };
    componentsButton.setButtonText(TRANS("Components"));
    componentsButton.onClick = [this] { showPage(Page::components); };
    saveButton.setButtonText(TRANS("Save amp..."));
    for (auto* button : {&frontPanelButton, &componentsButton, &saveButton}) {
        addChildComponent(button);
    }
    for (const int index : shownParameters) {
        addControl(index, colour);
    }
    setValues(unit.parameters);
    setModulation(unit.modulation);
    showPage(Page::frontPanel);
}

void ControlPages::addControl(int index, juce::Colour colour) {
    const auto& description = edits.description(index);
    const bool isComponent = description.group == engine::ParameterGroup::components;
    Control control{
        .index = index,
        .page = hasComponentPage && isComponent ? Page::components : Page::frontPanel,
        .knob = nullptr,
        .choice = nullptr,
    };
    if (description.choices.empty()) {
        control.knob = makeKnob(index, colour);
        control.knob->setCompact(control.page == Page::components);
    } else {
        control.choice = makeChoice(index);
    }
    addChildComponent(control.component());
    controls.push_back(std::move(control));
}

std::unique_ptr<ParameterKnob> ControlPages::makeKnob(int index, juce::Colour colour) {
    auto knob = std::make_unique<ParameterKnob>(edits.description(index), colour);
    knob->setAutomationSlot(edits.automationSlot(index));
    knob->onEditStarted = [this, index] { edits.begin(index); };
    knob->onValueChange = [this, index](float value) { edits.change(index, value); };
    knob->onEditFinished = [this, index] { edits.end(index); };
    connectKnobMenu(*knob, edits, index);
    return knob;
}

std::unique_ptr<ParameterChoice> ControlPages::makeChoice(int index) {
    auto choice = std::make_unique<ParameterChoice>(edits.description(index));
    choice->setAutomationSlot(edits.automationSlot(index));
    choice->onChosen = [this, index](float value) { edits.set(index, value); };
    return choice;
}

void ControlPages::setSaveAction(std::function<void()> action) {
    saveButton.setVisible(action != nullptr);
    saveButton.onClick = std::move(action);
}

void ControlPages::setValues(std::span<const float> values) {
    for (const auto& control : controls) {
        const float value = values[static_cast<std::size_t>(control.index)];
        if (control.choice != nullptr) {
            control.choice->setValue(value);
        } else if (!control.knob->isBeingDragged()) {
            control.knob->setValue(value);
        }
    }
}

void ControlPages::setModulation(std::span<const model::KnobModulation> modulation) {
    for (const auto& control : controls) {
        if (control.knob != nullptr) {
            control.knob->setModulation(modulation[static_cast<std::size_t>(control.index)]);
        }
    }
}

void ControlPages::showPage(Page newPage) {
    shownPage = hasComponentPage ? newPage : Page::frontPanel;
    frontPanelButton.setVisible(hasComponentPage);
    componentsButton.setVisible(hasComponentPage);
    frontPanelButton.setToggleState(shownPage == Page::frontPanel, juce::dontSendNotification);
    componentsButton.setToggleState(shownPage == Page::components, juce::dontSendNotification);
    for (const auto& control : controls) {
        control.component().setVisible(control.page == shownPage);
    }
}

std::vector<const ControlPages::Control*> ControlPages::controlsOn(Page page) const {
    std::vector<const Control*> result;
    for (const auto& control : controls) {
        if (control.page == page) {
            result.push_back(&control);
        }
    }
    return result;
}

void ControlPages::resized() {
    auto area = getLocalBounds();
    if (hasComponentPage) {
        auto row = area.removeFromTop(pageRowHeight);
        frontPanelButton.setBounds(row.removeFromLeft(pageButtonWidth));
        row.removeFromLeft(gap);
        componentsButton.setBounds(row.removeFromLeft(pageButtonWidth));
        saveButton.setBounds(row.removeFromRight(pageButtonWidth));
        area.removeFromTop(gap);
        layOutComponents(area);
    }
    layOutFrontPanel(area);
}

void ControlPages::layOutFrontPanel(juce::Rectangle<int> area) {
    const auto shown = controlsOn(Page::frontPanel);
    const int number = static_cast<int>(shown.size());
    if (number == 0) {
        return;
    }
    const bool isCramped =
        rowsFor(number, area.getWidth(), knobWidth) * lowestComfortableKnob > area.getHeight();
    const int width = isCramped ? narrowKnobWidth : knobWidth;
    const int height =
        juce::jmin(knobHeight, area.getHeight() / rowsFor(number, area.getWidth(), width));

    juce::FlexBox box;
    box.flexWrap = juce::FlexBox::Wrap::wrap;
    box.justifyContent = juce::FlexBox::JustifyContent::center;
    box.alignContent = juce::FlexBox::AlignContent::center;
    for (const auto* control : shown) {
        box.items.add(
            juce::FlexItem(control->component())
                .withWidth(static_cast<float>(width))
                .withHeight(static_cast<float>(height))
        );
    }
    box.performLayout(area);
}

/// Lines the lists up in columns, which are easier to scan than centred rows.
void ControlPages::layOutComponents(juce::Rectangle<int> area) {
    const auto shown = controlsOn(Page::components);
    const int number = static_cast<int>(shown.size());
    const int mostColumns = juce::jlimit(1, number, area.getWidth() / componentWidth);
    // Spreads them evenly, so that no row has only one left.
    const int columns = rowsFor(number, rowsFor(number, mostColumns, 1), 1);
    const int width = juce::jmin(widestComponent, area.getWidth() / columns);
    const int rows = rowsFor(number, columns, 1);
    const int height = juce::jmin(componentHeight, area.getHeight() / rows);
    area = area.withSizeKeepingCentre(width * columns, height * rows);
    for (int i = 0; i < number; ++i) {
        shown[static_cast<std::size_t>(i)]->component().setBounds(
            area.getX() + i % columns * width, area.getY() + i / columns * height, width, height
        );
    }
}

} // namespace valtor::ui
