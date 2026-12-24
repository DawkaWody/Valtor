#pragma once

#include "model/rig/SceneList.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <optional>

namespace valtor::ui {

/// A row of buttons that select, copy and name the scenes of a rig.
class SceneBar final : public juce::Component {
public:
    SceneBar();

    /// Shows the scenes as they are now. Cheap if nothing changed.
    void update(const model::SceneList& scenes);

    /// The same as clicking the button of a scene: selects it, or copies to it
    /// after a click on "Copy to...".
    void choose(int scene);

    /// The scene with this number on the keyboard, if it is a scene's key.
    [[nodiscard]] static std::optional<int> sceneForKey(const juce::KeyPress& key);

    /// Makes the next chosen scene the destination of a copy.
    void setCopying(bool shouldCopy);

    /// Opens a field for the name of the scene that plays.
    void startRenaming();

    [[nodiscard]] juce::TextEditor& nameEditor() { return nameField; }

    void resized() override;

    /// Escape ends copying.
    bool keyPressed(const juce::KeyPress& key) override;

    std::function<void(int scene)> onSelected;
    std::function<void(int scene)> onCopied;
    std::function<void(int scene, const juce::String& name)> onRenamed;

private:
    /// Cuts a long name off instead of making it smaller.
    class SceneButton final : public juce::TextButton {
    public:
        void paintButton(juce::Graphics& graphics, bool isHighlighted, bool isDown) override;
    };

    void updateButton(int scene);
    void finishRenaming(bool shouldKeep);

    model::SceneList shown;
    bool isCopying = false;
    int renamedScene = 0;
    std::array<SceneButton, engine::numScenes> buttons;
    juce::TextButton renameButton;
    juce::TextButton copyButton;
    juce::TextEditor nameField;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SceneBar)
};

} // namespace valtor::ui
