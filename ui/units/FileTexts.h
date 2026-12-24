#pragma once

#include "model/rig/RigController.h"

#include <juce_core/juce_core.h>

namespace valtor::ui {

/// The words around a kind of file that a unit can load.
struct FileTexts {
    /// Without the dots that announce a dialog.
    juce::String loadButton;
    juce::String removeButton;
    juce::String dialogTitle;
    juce::String filePattern;
    juce::String withoutFile;
    /// Followed by the file's name.
    juce::String fileMissing;
};

[[nodiscard]] FileTexts fileTextsFor(engine::FileKind kind);

/// Says in plain words why a file was refused. Empty if no reason is known.
[[nodiscard]] juce::String problemText(engine::FileProblem problem);

/// What the user should know about a unit's file at the moment. Can be empty.
[[nodiscard]] juce::String fileHint(const model::UnitInfo& unit);

} // namespace valtor::ui
