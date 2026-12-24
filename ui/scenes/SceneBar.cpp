#include "ui/scenes/SceneBar.h"

#include "ui/theme/Colours.h"

#include <algorithm>

namespace valtor::ui {

namespace {

constexpr int gap = 4;
constexpr int groupGap = 8;
constexpr int textPadding = 3;
constexpr float fontHeight = 14.0F;
constexpr int actionWidth = 74;
constexpr int nameFieldWidth = 180;
constexpr int maximumNameLength = 24;

juce::String nameOf(const model::SceneList& scenes, int scene) {
    const auto& name = scenes.names[static_cast<std::size_t>(scene)];
    return name ? juce::String::fromUTF8(name->c_str()) : juce::String{};
}

} // namespace

void SceneBar::SceneButton::paintButton(juce::Graphics& graphics, bool isHighlighted, bool isDown) {
    auto& look = getLookAndFeel();
    const auto background = getToggleState() ? buttonOnColourId : buttonColourId;
    look.drawButtonBackground(graphics, *this, findColour(background), isHighlighted, isDown);
    graphics.setColour(findColour(getToggleState() ? textColourOnId : textColourOffId));
    graphics.setFont(look.getTextButtonFont(*this, getHeight()).withHeight(fontHeight));
    graphics.drawText(
        getButtonText(), getLocalBounds().reduced(textPadding, 0), juce::Justification::centred
    );
}

SceneBar::SceneBar() {
    for (int scene = 0; scene < engine::numScenes; ++scene) {
        auto& button = buttons[static_cast<std::size_t>(scene)];
        button.onClick = [this, scene] { choose(scene); };
        button.setTriggeredOnMouseDown(true); // Sooner than on release.
        button.setColour(juce::TextButton::buttonOnColourId, colours::accent);
        button.setColour(juce::TextButton::textColourOnId, colours::background);
        addAndMakeVisible(button);
        updateButton(scene);
    }

    renameButton.setButtonText(TRANS("Rename"));
    renameButton.setTooltip(TRANS("Name the scene that plays"));
    renameButton.onClick = [this] { startRenaming(); };
    addAndMakeVisible(renameButton);
    copyButton.setButtonText(TRANS("Copy to..."));
    copyButton.setTooltip(
        TRANS("Copy the settings of the scene that plays to the scene you choose next")
    );
    copyButton.onClick = [this] { setCopying(!isCopying); };
    addAndMakeVisible(copyButton);

    nameField.setTitle(TRANS("Name of the scene"));
    nameField.setInputRestrictions(maximumNameLength);
    nameField.onReturnKey = [this] { finishRenaming(true); };
    nameField.onEscapeKey = [this] { finishRenaming(false); };
    nameField.onFocusLost = [this] { finishRenaming(true); };
    addChildComponent(nameField);
}

void SceneBar::update(const model::SceneList& scenes) {
    if (scenes == shown) {
        return;
    }
    shown = scenes;
    for (int scene = 0; scene < engine::numScenes; ++scene) {
        updateButton(scene);
    }
}

void SceneBar::updateButton(int scene) {
    auto& button = buttons[static_cast<std::size_t>(scene)];
    const juce::String number{scene + 1};
    const auto name = nameOf(shown, scene);
    const bool isUsed = shown.isUsed(scene);
    const auto label = name.isEmpty() ? number : number + " " + name;
    const auto title = TRANS("Scene") + " " + label;

    button.setButtonText(label);
    button.setToggleState(scene == shown.selected, juce::dontSendNotification);
    button.setColour(
        juce::TextButton::textColourOffId, isUsed ? colours::text : colours::quietText
    );
    button.setColour(
        juce::TextButton::buttonColourId, isUsed ? colours::panel : colours::background
    );
    button.setTitle(isUsed ? title : title + ", " + TRANS("empty"));
    const auto hint = isUsed ? juce::String{}
                             : "\n" + TRANS("Empty. It starts as a copy of the scene that plays.");
    button.setTooltip(title + " (" + TRANS("key") + " " + number + ")" + hint);
}

void SceneBar::choose(int scene) {
    if (!isCopying) {
        if (onSelected) {
            onSelected(scene);
        }
        return;
    }
    setCopying(false);
    if (scene != shown.selected && onCopied) {
        onCopied(scene);
    }
}

void SceneBar::setCopying(bool shouldCopy) {
    isCopying = shouldCopy;
    copyButton.setButtonText(shouldCopy ? TRANS("Cancel") : TRANS("Copy to..."));
    copyButton.setToggleState(shouldCopy, juce::dontSendNotification);
}

std::optional<int> SceneBar::sceneForKey(const juce::KeyPress& key) {
    const auto modifiers = key.getModifiers();
    if (modifiers.isCtrlDown() || modifiers.isAltDown() || modifiers.isCommandDown()) {
        return std::nullopt;
    }
    // The typed character also covers keyboards where digits need Shift.
    const auto character = key.getTextCharacter();
    const auto typed = character != 0 ? character : static_cast<juce::juce_wchar>(key.getKeyCode());
    if (typed >= L'1' && typed < L'1' + engine::numScenes) {
        return static_cast<int>(typed - L'1');
    }
    static const std::array numberPad{
        juce::KeyPress::numberPad1,
        juce::KeyPress::numberPad2,
        juce::KeyPress::numberPad3,
        juce::KeyPress::numberPad4,
        juce::KeyPress::numberPad5,
        juce::KeyPress::numberPad6,
        juce::KeyPress::numberPad7,
        juce::KeyPress::numberPad8,
    };
    static_assert(numberPad.size() == engine::numScenes);
    const auto pad = std::ranges::find(numberPad, key.getKeyCode());
    return pad != numberPad.end() ? std::optional{static_cast<int>(pad - numberPad.begin())}
                                  : std::nullopt;
}

bool SceneBar::keyPressed(const juce::KeyPress& key) {
    if (isCopying && key == juce::KeyPress::escapeKey) {
        setCopying(false);
        return true;
    }
    return false;
}

void SceneBar::startRenaming() {
    setCopying(false);
    renamedScene = shown.selected;
    nameField.setText(nameOf(shown, renamedScene), juce::dontSendNotification);
    nameField.selectAll();
    nameField.setVisible(true);
    nameField.toFront(false);
    resized();
    if (isShowing()) {
        nameField.grabKeyboardFocus();
    }
}

void SceneBar::finishRenaming(bool shouldKeep) {
    if (!nameField.isVisible()) {
        return;
    }
    const auto name = nameField.getText().trim();
    nameField.setVisible(false); // Also loses the focus, which calls this again.
    if (shouldKeep && name != nameOf(shown, renamedScene) && onRenamed) {
        onRenamed(renamedScene, name);
    }
}

void SceneBar::resized() {
    auto area = getLocalBounds();
    copyButton.setBounds(area.removeFromRight(actionWidth));
    area.removeFromRight(gap);
    renameButton.setBounds(area.removeFromRight(actionWidth));
    area.removeFromRight(groupGap);

    const auto row = area;
    for (int scene = 0; scene < engine::numScenes; ++scene) {
        const int width =
            (area.getWidth() - gap * (engine::numScenes - 1 - scene)) / (engine::numScenes - scene);
        buttons[static_cast<std::size_t>(scene)].setBounds(area.removeFromLeft(width));
        area.removeFromLeft(gap);
    }
    const auto& renamed = buttons[static_cast<std::size_t>(renamedScene)];
    nameField.setBounds(renamed.getBounds().withWidth(nameFieldWidth).constrainedWithin(row));
}

} // namespace valtor::ui
