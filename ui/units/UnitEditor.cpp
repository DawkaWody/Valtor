#include "ui/units/UnitEditor.h"

#include "engine/core/ParameterPosition.h"
#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"
#include "ui/units/FileTexts.h"

namespace valtor::ui {

namespace {

constexpr int padding = 16;
constexpr int titleHeight = 32;
constexpr int hintHeight = 20;
constexpr int buttonWidth = 90;
constexpr int buttonGap = 8;
constexpr int automateButtonWidth = 110;
constexpr int fileRowHeight = 30;
constexpr int fileButtonWidth = 130;
constexpr int knobWidth = 104;
constexpr int knobHeight = 128;
constexpr float titleFontSize = 22.0F;
constexpr float cornerSize = 8.0F;
constexpr int colourBarHeight = 4;

} // namespace

UnitEditor::UnitEditor(model::RigController& rigController, AutomationHost* automationHost)
    : rig(rigController)
    , automation(automationHost)
    , colour(colours::utility) {
    name.setFont(juce::FontOptions{titleFontSize, juce::Font::bold});
    soundHint.setMinimumHorizontalScale(0.7F);
    circuitHint.setMinimumHorizontalScale(0.7F);
    circuitHint.setColour(juce::Label::textColourId, colours::quietText);

    onButton.setButtonText(TRANS("On"));
    onButton.onClick = [this] {
        if (shownUnit) {
            rig.setBypassed(*shownUnit, !onButton.getToggleState());
            notifyEdited();
        }
    };
    removeButton.setButtonText(TRANS("Remove"));
    removeButton.onClick = [this] {
        if (shownUnit) {
            rig.removeUnit(*shownUnit);
            notifyEdited();
        }
    };
    automateButton.setButtonText(TRANS("Automate..."));
    automateButton.setTooltip(TRANS("Choose what your DAW can move"));
    automateButton.onClick = [this] { showAutomationMenu(); };
    loadButton.onClick = [this] { chooseFile(); };
    builtInButton.onClick = [this] {
        if (shownUnit) {
            rig.clearFile(*shownUnit);
            notifyEdited();
        }
    };

    for (juce::Component* child : std::initializer_list<juce::Component*>{
             &name,
             &soundHint,
             &circuitHint,
             &onButton,
             &removeButton,
             &automateButton,
             &fileLabel,
             &loadButton,
             &builtInButton,
         }) {
        addChildComponent(child);
    }
    show(std::nullopt);
}

void UnitEditor::show(const std::optional<model::UnitInfo>& unit) {
    shownUnit = unit ? std::optional{unit->instanceId} : std::nullopt;
    knobs.clear();

    for (juce::Component* child :
         std::initializer_list<juce::Component*>{&circuitHint, &onButton, &removeButton}) {
        child->setVisible(unit.has_value());
    }
    automateButton.setVisible(unit.has_value() && automation != nullptr);
    const bool hasFile = unit && unit->description->fileKind != engine::FileKind::none;
    fileLabel.setVisible(hasFile);
    loadButton.setVisible(hasFile);
    builtInButton.setVisible(hasFile);
    name.setVisible(true);
    soundHint.setVisible(true);

    if (unit) {
        const auto& description = *unit->description;
        colour = styleFor(description.category).colour;
        fileKind = description.fileKind;
        name.setText(translated(description.name), juce::dontSendNotification);
        soundHint.setText(translated(description.soundHint), juce::dontSendNotification);
        circuitHint.setText(translated(description.circuitHint), juce::dontSendNotification);
        onButton.setToggleState(!unit->isBypassed, juce::dontSendNotification);
        for (int i = 0; i < static_cast<int>(description.parameters.size()); ++i) {
            addKnob(*unit, i);
        }
        if (hasFile) {
            showFile(*unit);
        } else {
            circuitHint.setColour(juce::Label::textColourId, colours::quietText);
        }
    } else {
        colour = colours::utility;
        name.setText(TRANS("Nothing here yet"), juce::dontSendNotification);
        soundHint.setText(TRANS("Press + to add an amp or effect."), juce::dontSendNotification);
    }
    resized();
    repaint();
}

void UnitEditor::addKnob(const model::UnitInfo& unit, int index) {
    const auto position = static_cast<std::size_t>(index);
    auto knob = std::make_unique<ParameterKnob>(unit.description->parameters[position], colour);
    knob->setValue(unit.parameters[position]);
    knob->onValueChange = [this, id = unit.instanceId, index](float value) {
        rig.setParameter(id, index, value);
    };
    const int slot = unit.automationSlots[position];
    if (automation != nullptr && slot != engine::noAutomationSlot) {
        const auto& parameter = unit.description->parameters[position];
        knob->setAutomationSlot(slot);
        knob->onEditStarted = [this, slot] { automation->beginMove(slot); };
        knob->onValueChange = [this, id = unit.instanceId, index, slot, &parameter](float value) {
            rig.setParameter(id, index, value);
            automation->move(slot, engine::positionOfValue(parameter, value));
        };
        knob->onEditFinished = [this, slot] {
            automation->endMove(slot);
            notifyEdited();
        };
    } else {
        knob->onEditFinished = [this] { notifyEdited(); };
    }
    addAndMakeVisible(*knob);
    knobs.push_back(std::move(knob));
}

void UnitEditor::updateValues(const model::UnitInfo& unit) {
    if (unit.instanceId != shownUnit || unit.parameters.size() != knobs.size()) {
        return;
    }
    onButton.setToggleState(!unit.isBypassed, juce::dontSendNotification);
    for (std::size_t i = 0; i < knobs.size(); ++i) {
        if (!knobs[i]->isBeingDragged()) {
            knobs[i]->setValue(unit.parameters[i]);
        }
    }
}

void UnitEditor::toggleAutomation(int index) {
    for (const auto& unit : rig.units()) {
        if (unit.instanceId != shownUnit) {
            continue;
        }
        if (unit.automationSlots.at(static_cast<std::size_t>(index)) != engine::noAutomationSlot) {
            rig.clearAutomation(unit.instanceId, index);
        } else {
            rig.assignAutomation(unit.instanceId, index);
        }
        notifyEdited();
    }
}

void UnitEditor::showAutomationMenu() {
    juce::PopupMenu menu;
    menu.addSectionHeader(TRANS("Your DAW can move:"));
    for (const auto& unit : rig.units()) {
        if (unit.instanceId != shownUnit) {
            continue;
        }
        const auto knobDescriptions = unit.description->parameters;
        for (std::size_t i = 0; i < unit.automationSlots.size(); ++i) {
            const int slot = unit.automationSlots[i];
            const bool isAssigned = slot != engine::noAutomationSlot;
            auto text = i < knobDescriptions.size() ? translated(knobDescriptions[i].name)
                                                    : TRANS("On/off switch");
            if (isAssigned) {
                text << " (" << TRANS("slot") << " " << slot + 1 << ")";
            }
            menu.addItem(text, true, isAssigned, [this, i] {
                toggleAutomation(static_cast<int>(i));
            });
        }
    }
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(automateButton).withDeletionCheck(*this)
    );
}

void UnitEditor::showFile(const model::UnitInfo& unit) {
    const auto texts = fileTextsFor(unit.description->fileKind);
    loadButton.setButtonText(texts.loadButton);
    builtInButton.setButtonText(texts.removeButton);
    builtInButton.setEnabled(!unit.file.empty());

    const auto fileName =
        juce::File::createFileWithoutCheckingPath(juce::String::fromUTF8(unit.file.c_str()))
            .getFileName();
    juce::String text = texts.withoutFile;
    if (unit.isFileMissing) {
        text = texts.fileMissing + " " + fileName;
    } else if (!unit.file.empty()) {
        text = fileName;
    }
    showFileMessage(text, fileHint(unit), unit.isFileMissing);
}

void UnitEditor::showFileMessage(
    const juce::String& text, const juce::String& hint, bool isWarning
) {
    fileLabel.setText(text, juce::dontSendNotification);
    fileLabel.setColour(juce::Label::textColourId, isWarning ? colours::warning : colours::text);
    if (hint.isNotEmpty()) {
        circuitHint.setText(hint, juce::dontSendNotification);
    }
    const bool isHintWarning = isWarning && hint.isNotEmpty();
    circuitHint.setColour(
        juce::Label::textColourId, isHintWarning ? colours::warning : colours::quietText
    );
}

void UnitEditor::chooseFile() {
    const auto texts = fileTextsFor(fileKind);
    fileChooser =
        std::make_unique<juce::FileChooser>(texts.dialogTitle, juce::File{}, texts.filePattern);
    constexpr auto browserFlags =
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    fileChooser->launchAsync(browserFlags, [this](const juce::FileChooser& chooser) {
        if (const auto file = chooser.getResult(); file != juce::File{}) {
            loadFile(file);
        }
    });
}

void UnitEditor::loadFile(const juce::File& file) {
    if (!shownUnit) {
        return;
    }
    const std::string path = file.getFullPathName().toStdString();
    if (rig.loadFile(*shownUnit, std::u8string{path.begin(), path.end()})) {
        notifyEdited();
        return;
    }
    showFileMessage(
        TRANS("This file can't be used:") + " " + file.getFileName(),
        problemText(rig.loadProblem()),
        true
    );
}

void UnitEditor::notifyEdited() const {
    if (onEdited) {
        onEdited();
    }
}

void UnitEditor::paint(juce::Graphics& graphics) {
    auto bounds = getLocalBounds();
    graphics.setColour(colours::panel);
    graphics.fillRoundedRectangle(bounds.toFloat(), cornerSize);
    graphics.setColour(colour);
    graphics.fillRect(bounds.removeFromTop(colourBarHeight).reduced(padding, 0));
}

void UnitEditor::resized() {
    auto area = getLocalBounds().reduced(padding);
    auto titleRow = area.removeFromTop(titleHeight);
    removeButton.setBounds(titleRow.removeFromRight(buttonWidth));
    titleRow.removeFromRight(buttonGap);
    if (automateButton.isVisible()) {
        automateButton.setBounds(titleRow.removeFromRight(automateButtonWidth));
        titleRow.removeFromRight(buttonGap);
    }
    onButton.setBounds(titleRow.removeFromRight(buttonWidth));
    name.setBounds(titleRow);
    soundHint.setBounds(area.removeFromTop(hintHeight));
    circuitHint.setBounds(area.removeFromTop(hintHeight));

    if (fileLabel.isVisible()) {
        auto fileRow = area.removeFromBottom(fileRowHeight);
        loadButton.setBounds(fileRow.removeFromLeft(fileButtonWidth));
        fileRow.removeFromLeft(buttonGap);
        builtInButton.setBounds(fileRow.removeFromLeft(fileButtonWidth));
        fileRow.removeFromLeft(buttonGap);
        fileLabel.setBounds(fileRow);
    }
    layOutKnobs(area);
}

void UnitEditor::layOutKnobs(juce::Rectangle<int> area) {
    juce::FlexBox box;
    box.flexWrap = juce::FlexBox::Wrap::wrap;
    box.justifyContent = juce::FlexBox::JustifyContent::center;
    box.alignContent = juce::FlexBox::AlignContent::center;

    // With many knobs, two rows have to share the height.
    const int knobsPerRow = juce::jmax(1, area.getWidth() / knobWidth);
    const int rows = (static_cast<int>(knobs.size()) + knobsPerRow - 1) / knobsPerRow;
    const int height = rows > 0 ? juce::jmin(knobHeight, area.getHeight() / rows) : knobHeight;
    for (const auto& knob : knobs) {
        box.items.add(
            juce::FlexItem(*knob)
                .withWidth(static_cast<float>(knobWidth))
                .withHeight(static_cast<float>(height))
        );
    }
    box.performLayout(area);
}

} // namespace valtor::ui
