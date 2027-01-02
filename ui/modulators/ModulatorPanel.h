#pragma once

#include "model/rig/RigController.h"
#include "ui/modulators/ModulatorControls.h"
#include "ui/modulators/TargetList.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace valtor::ui {

/// Adds, edits and removes the modulators of the rig. It shows one at a time, with
/// its settings on the left and the knobs it moves on the right.
class ModulatorPanel final : public juce::Component {
public:
    explicit ModulatorPanel(model::RigController& rigController);
    ~ModulatorPanel() override;

    /// Shows the modulators as they are now. Call it regularly while the panel is
    /// visible. Controls are only replaced here, never while they handle a click.
    void update();

    void add(engine::ModulatorKind kind);
    void removeSelected();

    /// Shows a modulator by its number from 0, if it exists.
    void select(int modulator);

    [[nodiscard]] std::optional<int> selected() const { return selectedModulator; }

    /// Nothing if the rig has no modulators.
    [[nodiscard]] ModulatorControls* controls() const { return settings.get(); }

    [[nodiscard]] TargetList* targets() const { return targetList.get(); }

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    /// Called after each finished change.
    std::function<void()> onEdited;

private:
    class Tab;

    void showTabs(const std::vector<model::ModulatorInfo>& modulators);
    void showSelected(const std::vector<model::ModulatorInfo>& modulators);
    void showAddMenu();
    void notifyEdited() const;

    model::RigController& rig;
    std::optional<int> selectedModulator;
    std::vector<std::unique_ptr<Tab>> tabs;
    juce::TextButton addButton;
    juce::TextButton removeButton;
    juce::Label emptyHint;
    std::unique_ptr<ModulatorControls> settings;
    std::unique_ptr<TargetList> targetList;
    /// What the controls were made for.
    std::optional<std::pair<int, engine::ModulatorKind>> shown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulatorPanel)
};

} // namespace valtor::ui
