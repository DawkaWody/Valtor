#include "ui/units/UnitEditor.h"

#include "engine/cab/MicrophoneParameters.h"
#include "ui/theme/Colours.h"
#include "ui/units/CategoryStyle.h"
#include "ui/units/FileTexts.h"
#include "ui/units/KnobMenu.h"

#include <algorithm>
#include <utility>

namespace valtor::ui {

namespace {

constexpr int padding = 16;
constexpr int titleHeight = 32;
constexpr int hintHeight = 20;
constexpr int onButtonWidth = 60;
constexpr int removeButtonWidth = 100;
constexpr int sharedRemoveButtonWidth = 172;
constexpr int buttonGap = 8;
constexpr int automateButtonWidth = 110;
constexpr int fileRowHeight = 30;
constexpr int fileButtonWidth = 130;
constexpr int sharedFileButtonWidth = 200;
constexpr int panelGap = 6;
constexpr int knobWidth = 104;
constexpr int knobHeight = 128;
constexpr float titleFontSize = 22.0F;
constexpr float cornerSize = 8.0F;
constexpr int colourBarHeight = 4;

/// More than the scene that plays.
bool hasSeveralScenes(const model::SceneList& scenes) {
    return std::ranges::count_if(scenes.names, [](const auto& name) { return name.has_value(); }) >
           1;
}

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
    const auto previousUnit =
        std::exchange(shownUnit, unit ? std::optional{unit->instanceId} : std::nullopt);
    const auto previousPage =
        microphonePanel ? microphonePanel->page() : MicrophonePanel::Page::microphone1;
    knobs.clear();
    microphonePanel.reset();

    isPathMix = unit && unit->isPathMix;
    circuitHint.setVisible(unit.has_value());
    onButton.setVisible(unit.has_value() && !isPathMix);
    removeButton.setVisible(unit.has_value());
    removeButton.setTooltip(
        isPathMix ? TRANS("Remove this path with its units. The other path stays in the chain.")
                  : juce::String{}
    );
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
        auto hint = translated(description.soundHint);
        if (fileKind == engine::FileKind::neuralCapture) {
            hint << " " << TRANS("Eco and High don't change it.");
        }
        soundHint.setText(hint, juce::dontSendNotification);
        circuitHint.setText(translated(description.circuitHint), juce::dontSendNotification);
        onButton.setToggleState(!unit->isBypassed, juce::dontSendNotification);
        showControls(*unit);
        if (microphonePanel && previousUnit == shownUnit) {
            microphonePanel->showPage(previousPage);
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
        fileKind = engine::FileKind::none;
    }
    isSharedByScenes = hasSeveralScenes(rig.scenes());
    updateSharedButtons();
    resized();
    repaint();
}

void UnitEditor::showControls(const model::UnitInfo& unit) {
    const ParameterEdits edits{rig, automation, unit, [this] { notifyEdited(); }};
    if (MicrophonePanel::canShow(unit)) {
        microphonePanel = std::make_unique<MicrophonePanel>(edits, unit, colour);
        addAndMakeVisible(*microphonePanel);
        return;
    }
    for (int i = 0; i < static_cast<int>(unit.description->parameters.size()); ++i) {
        if (isUsed(unit, i)) {
            addKnob(edits, unit, i);
        }
    }
}

/// Without a microphone panel, microphone parameters have no effect.
bool UnitEditor::isUsed(const model::UnitInfo& unit, int index) {
    const auto parameters = unit.description->parameters;
    const auto position = static_cast<std::size_t>(index);
    return position >= parameters.size() || MicrophonePanel::canShow(unit) ||
           !engine::microphone_ids::isMicrophoneId(parameters[position].id);
}

void UnitEditor::addKnob(const ParameterEdits& edits, const model::UnitInfo& unit, int index) {
    auto knob = std::make_unique<ParameterKnob>(edits.description(index), colour);
    knob->setValue(unit.parameters[static_cast<std::size_t>(index)]);
    knob->setAutomationSlot(edits.automationSlot(index));
    knob->onEditStarted = [edits, index] { edits.begin(index); };
    knob->onValueChange = [edits, index](float value) { edits.change(index, value); };
    knob->onEditFinished = [edits, index] { edits.end(index); };
    knob->setModulation(unit.modulation[static_cast<std::size_t>(index)]);
    connectKnobMenu(*knob, edits, index);
    addAndMakeVisible(*knob);
    knobs.push_back({.index = index, .component = std::move(knob)});
}

void UnitEditor::updateValues(const model::UnitInfo& unit) {
    if (unit.instanceId != shownUnit) {
        return;
    }
    if (const bool isShared = hasSeveralScenes(rig.scenes()); isShared != isSharedByScenes) {
        isSharedByScenes = isShared;
        updateSharedButtons();
        resized();
    }
    onButton.setToggleState(!unit.isBypassed, juce::dontSendNotification);
    if (microphonePanel) {
        microphonePanel->setValues(unit.parameters);
        microphonePanel->setModulation(unit.modulation);
    }
    for (const auto& [index, knob] : knobs) {
        knob->setModulation(unit.modulation[static_cast<std::size_t>(index)]);
        if (!knob->isBeingDragged()) {
            knob->setValue(unit.parameters[static_cast<std::size_t>(index)]);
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
            if (!isUsed(unit, static_cast<int>(i))) {
                continue;
            }
            if (unit.isPathMix && i == knobDescriptions.size()) {
                continue; // A path has no switch.
            }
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

void UnitEditor::updateSharedButtons() {
    const auto scope = isSharedByScenes ? " " + TRANS("(all scenes)") : juce::String{};
    removeButton.setButtonText((isPathMix ? TRANS("Remove path") : TRANS("Remove")) + scope);
    if (fileKind != engine::FileKind::none) {
        const auto texts = fileTextsFor(fileKind);
        loadButton.setButtonText(texts.loadButton + scope + "...");
        builtInButton.setButtonText(texts.removeButton + scope);
    }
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
    removeButton.setBounds(
        titleRow.removeFromRight(isSharedByScenes ? sharedRemoveButtonWidth : removeButtonWidth)
    );
    titleRow.removeFromRight(buttonGap);
    if (automateButton.isVisible()) {
        automateButton.setBounds(titleRow.removeFromRight(automateButtonWidth));
        titleRow.removeFromRight(buttonGap);
    }
    onButton.setBounds(titleRow.removeFromRight(onButtonWidth));
    name.setBounds(titleRow);
    soundHint.setBounds(area.removeFromTop(hintHeight));
    circuitHint.setBounds(area.removeFromTop(hintHeight));

    if (fileLabel.isVisible()) {
        auto fileRow = area.removeFromBottom(fileRowHeight);
        const int width = isSharedByScenes ? sharedFileButtonWidth : fileButtonWidth;
        loadButton.setBounds(fileRow.removeFromLeft(width));
        fileRow.removeFromLeft(buttonGap);
        builtInButton.setBounds(fileRow.removeFromLeft(width));
        fileRow.removeFromLeft(buttonGap);
        fileLabel.setBounds(fileRow);
    }
    if (microphonePanel) {
        microphonePanel->setBounds(area.withTrimmedBottom(panelGap));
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
            juce::FlexItem(*knob.component)
                .withWidth(static_cast<float>(knobWidth))
                .withHeight(static_cast<float>(height))
        );
    }
    box.performLayout(area);
}

} // namespace valtor::ui
