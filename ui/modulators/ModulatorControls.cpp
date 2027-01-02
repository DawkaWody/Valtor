#include "ui/modulators/ModulatorControls.h"

#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"

#include <algorithm>
#include <span>

namespace valtor::ui {

namespace {

using engine::LfoSetting;
using engine::ModulatorKind;
using engine::SequencerSetting;

constexpr int gap = 8;
constexpr int rowHeight = 24;
constexpr int rowGap = 4;
constexpr int choiceColumnWidth = 168;
constexpr int choiceLabelWidth = 72;
constexpr int widestKnob = 104;
constexpr int highestKnob = 128;
constexpr int lowestDial = 96;

/// The rate or the length, whichever has no effect with the present timing.
int unusedSetting(ModulatorKind kind, std::span<const float> values) {
    const auto pick = [values](int sync, int rate, int length) {
        return values[static_cast<std::size_t>(sync)] < 0.5F ? length : rate;
    };
    switch (kind) {
    case ModulatorKind::lfo:
        return pick(LfoSetting::sync, LfoSetting::rate, LfoSetting::length);
    case ModulatorKind::stepSequencer:
        return pick(SequencerSetting::sync, SequencerSetting::rate, SequencerSetting::length);
    case ModulatorKind::envelopeFollower:
        break;
    }
    return -1;
}

} // namespace

ModulatorControls::ModulatorControls(
    model::RigController& rigController, const model::ModulatorInfo& modulator
)
    : rig(rigController)
    , number(modulator.number)
    , kind(modulator.kind) {
    const bool isSequencer = kind == ModulatorKind::stepSequencer;
    const auto parameters = engine::descriptionOf(kind).parameters;
    for (std::size_t i = 0; i < parameters.size(); ++i) {
        const int index = static_cast<int>(i);
        if (isSequencer && index >= SequencerSetting::firstLevel) {
            break; // These have bars of their own.
        }
        if (parameters[i].choices.empty()) {
            addKnob(index, parameters[i]);
        } else {
            addChoice(index, parameters[i]);
        }
    }
    levels.onChanged = [this](int step, float level) {
        change(SequencerSetting::firstLevel + step, level);
    };
    levels.onEditFinished = [this] { notifyEdited(); };
    addChildComponent(levels);
    levels.setVisible(isSequencer);
    update(modulator);
}

void ModulatorControls::addChoice(int index, const engine::ParameterDescription& description) {
    const auto name = translated(description.name);
    Choice choice{
        .index = index,
        .label = std::make_unique<juce::Label>(juce::String{}, name),
        .menu = std::make_unique<juce::ComboBox>(),
    };
    auto& menu = *choice.menu;
    choice.label->setMinimumHorizontalScale(0.7F);
    menu.setTitle(name);
    for (const auto& text : description.choices) {
        menu.addItem(translated(text), menu.getNumItems() + 1); // JUCE ids start at 1.
    }
    menu.onChange = [this, index, &menu] {
        change(index, static_cast<float>(menu.getSelectedItemIndex()));
        notifyEdited();
    };
    addAndMakeVisible(*choice.label);
    addAndMakeVisible(menu);
    choices.push_back(std::move(choice));
}

void ModulatorControls::addKnob(int index, const engine::ParameterDescription& description) {
    auto knob = std::make_unique<ParameterKnob>(description, colours::accent);
    knob->onValueChange = [this, index](float value) { change(index, value); };
    knob->onEditFinished = [this] { notifyEdited(); };
    addAndMakeVisible(*knob);
    knobs.push_back({.index = index, .component = std::move(knob)});
}

void ModulatorControls::change(int index, float value) const {
    rig.setModulatorParameter(number, index, value);
}

void ModulatorControls::notifyEdited() const {
    if (onEdited) {
        onEdited();
    }
}

void ModulatorControls::update(const model::ModulatorInfo& modulator) {
    const auto valueOf = [&modulator](int index) {
        return modulator.parameters[static_cast<std::size_t>(index)];
    };
    const int unused = unusedSetting(kind, modulator.parameters);
    bool hasLayoutChanged = false;
    const auto show = [&](int index, juce::Component& component) {
        const bool isUsed = index != unused;
        hasLayoutChanged = hasLayoutChanged || component.isVisible() != isUsed;
        component.setVisible(isUsed);
    };
    for (const auto& choice : choices) {
        choice.menu->setSelectedItemIndex(
            juce::roundToInt(valueOf(choice.index)), juce::dontSendNotification
        );
        show(choice.index, *choice.menu);
        show(choice.index, *choice.label);
    }
    for (const auto& knob : knobs) {
        if (!knob.component->isBeingDragged()) {
            knob.component->setValue(valueOf(knob.index));
        }
        show(knob.index, *knob.component);
    }
    if (kind == ModulatorKind::stepSequencer) {
        const auto numSteps =
            static_cast<std::size_t>(juce::roundToInt(valueOf(SequencerSetting::steps))) + 2;
        levels.setLevels(
            std::span{modulator.parameters}.subspan(SequencerSetting::firstLevel, numSteps)
        );
    }
    if (hasLayoutChanged) {
        resized();
    }
}

juce::Component* ModulatorControls::controlFor(int index) const {
    for (const auto& choice : choices) {
        if (choice.index == index) {
            return choice.menu.get();
        }
    }
    for (const auto& knob : knobs) {
        if (knob.index == index) {
            return knob.component.get();
        }
    }
    return nullptr;
}

void ModulatorControls::resized() {
    auto area = getLocalBounds();
    const int numChoices = static_cast<int>(std::ranges::count_if(choices, [](const auto& choice) {
        return choice.menu->isVisible();
    }));
    const int choicesHeight = numChoices * (rowHeight + rowGap) - rowGap;
    if (levels.isVisible()) {
        levels.setBounds(area.removeFromBottom(area.getHeight() - choicesHeight - gap));
        area.removeFromBottom(gap);
    }

    if (numChoices > 0) {
        auto column = area.removeFromLeft(choiceColumnWidth);
        column = column.withSizeKeepingCentre(column.getWidth(), choicesHeight);
        area.removeFromLeft(gap);
        for (const auto& choice : choices) {
            if (choice.menu->isVisible()) {
                auto row = column.removeFromTop(rowHeight);
                column.removeFromTop(rowGap);
                choice.label->setBounds(row.removeFromLeft(choiceLabelWidth));
                choice.menu->setBounds(row);
            }
        }
    }

    const int numKnobs = static_cast<int>(std::ranges::count_if(knobs, [](const auto& knob) {
        return knob.component->isVisible();
    }));
    const int width = juce::jmin(widestKnob, area.getWidth() / juce::jmax(1, numKnobs));
    auto row =
        area.withSizeKeepingCentre(width * numKnobs, juce::jmin(highestKnob, area.getHeight()));
    for (const auto& knob : knobs) {
        if (knob.component->isVisible()) {
            knob.component->setCompact(row.getHeight() < lowestDial);
            knob.component->setBounds(row.removeFromLeft(width));
        }
    }
}

} // namespace valtor::ui
