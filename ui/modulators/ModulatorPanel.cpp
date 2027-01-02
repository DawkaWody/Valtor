#include "ui/modulators/ModulatorPanel.h"

#include "ui/modulators/ModulatorStyle.h"
#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace valtor::ui {

namespace {

constexpr int padding = 12;
constexpr int rowHeight = 28;
constexpr int gap = 8;
constexpr int tabGap = 4;
constexpr int widestTab = 150;
constexpr int narrowTab = 130;
constexpr int addButtonWidth = 64;
constexpr int removeButtonWidth = 76;
constexpr double targetShare = 0.42;
constexpr int widestTargets = 420;
constexpr float cornerSize = 8.0F;
constexpr float valueLineHeight = 3.0F;

} // namespace

/// Selects a modulator. A line below its name shows where the modulator is now.
class ModulatorPanel::Tab final : public juce::TextButton {
public:
    explicit Tab(const model::ModulatorInfo& modulator)
        : number(modulator.number)
        , kind(modulator.kind) {
        const auto name = nameOfModulator(number, kind);
        setTitle(name);
        setTooltip(
            name + ": " + translated(engine::descriptionOf(kind).hint) + "\n" +
            TRANS("Modulators work the same in all scenes.")
        );
    }

    void setValue(float newValue) {
        if (std::abs(newValue - value) > 0.005F) {
            value = newValue;
            repaint();
        }
    }

    void resized() override {
        setButtonText(
            getWidth() < narrowTab ? shortNameOfModulator(number, kind)
                                   : nameOfModulator(number, kind)
        );
    }

    void paintOverChildren(juce::Graphics& graphics) override {
        const auto line =
            getLocalBounds().toFloat().reduced(4.0F, 2.0F).removeFromBottom(valueLineHeight);
        const float centre = line.getCentreX();
        const float end = centre + value * line.getWidth() / 2.0F;
        graphics.setColour(getToggleState() ? colours::background : colours::accent);
        graphics.fillRect(
            line.withX(std::min(centre, end)).withWidth(std::max(1.0F, std::abs(end - centre)))
        );
    }

    const int number;
    const engine::ModulatorKind kind;

private:
    float value = 0.0F;
};

ModulatorPanel::ModulatorPanel(model::RigController& rigController)
    : rig(rigController) {
    addButton.setButtonText(TRANS("Add..."));
    addButton.setTitle(TRANS("Add a modulator"));
    addButton.setTooltip(TRANS("Add an LFO, envelope follower or step sequencer"));
    addButton.onClick = [this] { showAddMenu(); };
    removeButton.setButtonText(TRANS("Remove"));
    removeButton.setTitle(TRANS("Remove this modulator"));
    removeButton.setTooltip(
        TRANS("Remove this modulator. Its knobs go back to where you set them.")
    );
    removeButton.onClick = [this] { removeSelected(); };
    emptyHint.setText(
        TRANS(
            "Modulators move knobs while you play: again and again, in a pattern, or with how "
            "hard you play. Press Add to start."
        ),
        juce::dontSendNotification
    );
    emptyHint.setColour(juce::Label::textColourId, colours::quietText);
    emptyHint.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(addButton);
    addChildComponent(removeButton);
    addChildComponent(emptyHint);
    update();
}

ModulatorPanel::~ModulatorPanel() = default;

void ModulatorPanel::update() {
    const auto modulators = rig.modulators();
    const bool haveSameTabs =
        std::ranges::equal(modulators, tabs, [](const auto& modulator, const auto& tab) {
            return modulator.number == tab->number && modulator.kind == tab->kind;
        });
    if (!haveSameTabs) {
        showTabs(modulators);
    }
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        tabs[i]->setValue(modulators[i].value);
    }
    showSelected(modulators);
}

void ModulatorPanel::showTabs(const std::vector<model::ModulatorInfo>& modulators) {
    tabs.clear();
    for (const auto& modulator : modulators) {
        auto& tab = *tabs.emplace_back(std::make_unique<Tab>(modulator));
        tab.onClick = [this, number = modulator.number] { select(number); };
        addAndMakeVisible(tab);
    }
    addButton.setEnabled(modulators.size() < std::size_t{engine::numModulators});
    removeButton.setVisible(!modulators.empty());
    emptyHint.setVisible(modulators.empty());
    resized();
}

void ModulatorPanel::showSelected(const std::vector<model::ModulatorInfo>& modulators) {
    auto info = std::ranges::find_if(modulators, [this](const auto& modulator) {
        return modulator.number == selectedModulator;
    });
    if (info == modulators.end()) {
        info = modulators.begin();
    }
    selectedModulator = info == modulators.end() ? std::nullopt : std::optional{info->number};
    for (const auto& tab : tabs) {
        tab->setToggleState(tab->number == selectedModulator, juce::dontSendNotification);
    }
    if (!selectedModulator) {
        settings.reset();
        targetList.reset();
        shown.reset();
        return;
    }
    if (const auto wanted = std::pair{info->number, info->kind}; shown != wanted) {
        shown = wanted;
        settings = std::make_unique<ModulatorControls>(rig, *info);
        settings->onEdited = [this] { notifyEdited(); };
        targetList = std::make_unique<TargetList>(rig, info->number);
        targetList->onEdited = [this] { notifyEdited(); };
        addAndMakeVisible(*settings);
        addAndMakeVisible(*targetList);
        resized();
    }
    settings->update(*info);
    targetList->update(rig.units());
}

void ModulatorPanel::select(int modulator) {
    selectedModulator = modulator;
}

void ModulatorPanel::add(engine::ModulatorKind kind) {
    if (const auto added = rig.addModulator(kind)) {
        select(*added);
        notifyEdited();
    }
}

void ModulatorPanel::removeSelected() {
    if (selectedModulator) {
        rig.removeModulator(*selectedModulator);
        notifyEdited();
    }
}

void ModulatorPanel::showAddMenu() {
    juce::PopupMenu menu;
    for (int i = 0; i < engine::numModulatorKinds; ++i) {
        const auto kind = static_cast<engine::ModulatorKind>(i);
        menu.addItem(translated(engine::descriptionOf(kind).name), [this, kind] { add(kind); });
    }
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(addButton).withDeletionCheck(*this)
    );
}

void ModulatorPanel::notifyEdited() const {
    if (onEdited) {
        onEdited();
    }
}

void ModulatorPanel::paint(juce::Graphics& graphics) {
    graphics.setColour(colours::panel);
    graphics.fillRoundedRectangle(getLocalBounds().toFloat(), cornerSize);
}

void ModulatorPanel::resized() {
    auto area = getLocalBounds().reduced(padding);
    auto header = area.removeFromTop(rowHeight);
    removeButton.setBounds(header.removeFromRight(removeButtonWidth));
    header.removeFromRight(gap);
    const int tabsWidth = header.getWidth() - addButtonWidth - gap;
    const int tabWidth =
        std::min(widestTab, tabsWidth / std::max(1, static_cast<int>(tabs.size())));
    for (const auto& tab : tabs) {
        tab->setBounds(header.removeFromLeft(tabWidth).withTrimmedRight(tabGap));
    }
    addButton.setBounds(header.removeFromLeft(addButtonWidth));
    area.removeFromTop(gap);
    emptyHint.setBounds(area);
    if (settings != nullptr) {
        targetList->setBounds(area.removeFromRight(
            std::min(widestTargets, juce::roundToInt(area.getWidth() * targetShare))
        ));
        area.removeFromRight(gap);
        settings->setBounds(area);
    }
}

} // namespace valtor::ui
