#include "ui/modulators/TargetList.h"

#include "ui/modulators/ModulatorStyle.h"
#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"

#include <algorithm>

namespace valtor::ui {

namespace {

constexpr int headerHeight = 24;
constexpr int addButtonWidth = 110;
constexpr int rowHeight = 26;
constexpr int gap = 4;
constexpr int amountWidth = 84;
constexpr int removeButtonWidth = 24;
constexpr float barOpacity = 0.5F;
constexpr double percent = 100.0;

} // namespace

/// One knob with the amount by which it is moved.
class TargetList::Row final : public juce::Component {
public:
    Row(TargetList& list, Target targetToShow, const juce::String& name)
        : target(targetToShow) {
        label.setText(name, juce::dontSendNotification);
        label.setTooltip(name);
        label.setMinimumHorizontalScale(0.7F);

        amount.setSliderStyle(juce::Slider::LinearBar);
        amount.setRange(-percent, percent, 1.0);
        amount.setDoubleClickReturnValue(true, percent * usualModulationAmount);
        amount.setTextValueSuffix(" %");
        amount.setTitle(TRANS("Amount") + " " + name);
        amount.setTooltip(TRANS(
            "How far the knob moves, as a share of its travel. Below zero it moves the other "
            "way."
        ));
        amount.setColour(juce::Slider::trackColourId, colours::accent.withAlpha(barOpacity));
        amount.setWantsKeyboardFocus(true);
        amount.setHasFocusOutline(true);
        amount.onValueChange = [this, &list] {
            list.rig.setModulation(
                target.unit,
                target.knob,
                list.modulator,
                static_cast<float>(amount.getValue() / percent)
            );
            if (!amount.isMouseButtonDown()) {
                list.notifyEdited();
            }
        };
        amount.onDragEnd = [&list] { list.notifyEdited(); };

        removeButton.setButtonText("x");
        removeButton.setTitle(TRANS("Stop moving") + " " + name);
        removeButton.setTooltip(TRANS("Stop moving this knob"));
        removeButton.onClick = [this, &list] { list.toggle(target.unit, target.knob); };

        addAndMakeVisible(label);
        addAndMakeVisible(amount);
        addAndMakeVisible(removeButton);
    }

    void show(float share) {
        if (!amount.isMouseButtonDown()) {
            amount.setValue(percent * share, juce::dontSendNotification);
        }
    }

    void resized() override {
        auto area = getLocalBounds().withTrimmedBottom(2);
        removeButton.setBounds(area.removeFromRight(removeButtonWidth));
        area.removeFromRight(gap);
        amount.setBounds(area.removeFromRight(amountWidth));
        label.setBounds(area);
    }

    const Target target;
    juce::Slider amount;

private:
    juce::Label label;
    juce::TextButton removeButton;
};

TargetList::TargetList(model::RigController& rigController, int modulatorNumber)
    : rig(rigController)
    , modulator(modulatorNumber) {
    heading.setText(TRANS("Moves"), juce::dontSendNotification);
    addButton.setButtonText(TRANS("Add knob..."));
    addButton.setTooltip(TRANS("Choose which knobs this modulator moves"));
    addButton.onClick = [this] {
        makeMenu().showMenuAsync(
            juce::PopupMenu::Options().withTargetComponent(addButton).withDeletionCheck(*this)
        );
    };
    emptyHint.setText(
        TRANS("Nothing yet. Add a knob here, or right-click any knob."), juce::dontSendNotification
    );
    emptyHint.setColour(juce::Label::textColourId, colours::quietText);
    emptyHint.setJustificationType(juce::Justification::centred);
    viewport.setViewedComponent(&content, false);
    viewport.setScrollBarsShown(true, false);
    addAndMakeVisible(heading);
    addAndMakeVisible(addButton);
    addAndMakeVisible(viewport);
    addAndMakeVisible(emptyHint);
}

TargetList::~TargetList() = default;

void TargetList::update(std::span<const model::UnitInfo> units) {
    std::vector<Target> targets;
    std::vector<float> amounts;
    for (const auto& unit : units) {
        for (std::size_t knob = 0; knob < unit.modulation.size(); ++knob) {
            const auto& amount =
                unit.modulation[knob].amounts.at(static_cast<std::size_t>(modulator));
            if (amount) {
                targets.push_back({.unit = unit.instanceId, .knob = static_cast<int>(knob)});
                amounts.push_back(*amount);
            }
        }
    }
    const bool isSame =
        std::ranges::equal(rows, targets, {}, [](const auto& row) { return row->target; });
    if (!isSame) {
        showRows(targets, units);
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        rows[i]->show(amounts[i]);
    }
}

void TargetList::showRows(
    const std::vector<Target>& targets, std::span<const model::UnitInfo> units
) {
    rows.clear();
    for (const auto& target : targets) {
        const auto unit = std::ranges::find(units, target.unit, &model::UnitInfo::instanceId);
        const auto name = nameOfTarget(*unit, static_cast<std::size_t>(target.knob));
        rows.push_back(std::make_unique<Row>(*this, target, name));
        content.addAndMakeVisible(*rows.back());
    }
    emptyHint.setVisible(rows.empty());
    layOutRows();
}

void TargetList::toggle(model::InstanceId unit, int knob) {
    for (const auto& info : rig.units()) {
        if (info.instanceId != unit) {
            continue;
        }
        const auto& modulation = info.modulation.at(static_cast<std::size_t>(knob));
        if (modulation.amounts.at(static_cast<std::size_t>(modulator))) {
            rig.clearModulation(unit, knob, modulator);
        } else {
            rig.setModulation(unit, knob, modulator, usualModulationAmount);
        }
        notifyEdited();
    }
}

juce::PopupMenu TargetList::makeMenu() {
    const bool isFull = numTargets() >= model::maximumModulatorTargets;
    juce::PopupMenu menu;
    for (const auto& unit : rig.units()) {
        juce::PopupMenu knobs;
        bool hasTarget = false;
        for (std::size_t i = 0; i < unit.modulation.size(); ++i) {
            const auto& parameter = unit.description->parameters[i];
            if (!engine::canBeModulated(parameter)) {
                continue;
            }
            const bool isMoved =
                unit.modulation[i].amounts.at(static_cast<std::size_t>(modulator)).has_value();
            hasTarget = hasTarget || isMoved;
            knobs.addItem(
                translated(parameter.name),
                isMoved || !isFull,
                isMoved,
                [this, id = unit.instanceId, i] { toggle(id, static_cast<int>(i)); }
            );
        }
        menu.addSubMenu(
            translated(unit.description->name),
            knobs,
            knobs.getNumItems() > 0,
            juce::Image{},
            hasTarget
        );
    }
    return menu;
}

juce::Slider& TargetList::amountSlider(int row) const {
    return rows.at(static_cast<std::size_t>(row))->amount;
}

void TargetList::notifyEdited() const {
    if (onEdited) {
        onEdited();
    }
}

void TargetList::resized() {
    auto area = getLocalBounds();
    auto header = area.removeFromTop(headerHeight);
    addButton.setBounds(header.removeFromRight(addButtonWidth));
    heading.setBounds(header);
    area.removeFromTop(gap);
    viewport.setBounds(area);
    emptyHint.setBounds(area);
    layOutRows();
}

void TargetList::layOutRows() {
    const int height = rowHeight * static_cast<int>(rows.size());
    const bool needsScrollBar = height > viewport.getHeight();
    const int width =
        viewport.getWidth() - (needsScrollBar ? viewport.getScrollBarThickness() + gap : 0);
    content.setSize(width, height);
    auto area = content.getLocalBounds();
    for (const auto& row : rows) {
        row->setBounds(area.removeFromTop(rowHeight));
    }
}

} // namespace valtor::ui
