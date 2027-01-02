#pragma once

#include "model/rig/RigController.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace valtor::ui {

/// The knobs that one modulator moves, and how far.
class TargetList final : public juce::Component {
public:
    TargetList(model::RigController& rigController, int modulatorNumber);
    ~TargetList() override;

    /// Follows changes made elsewhere, such as undo.
    void update(std::span<const model::UnitInfo> units);

    /// Lets the modulator move a knob, or stops it.
    void toggle(model::InstanceId unit, int knob);

    /// Every knob of the rig by unit, with a tick at those that are moved.
    [[nodiscard]] juce::PopupMenu makeMenu();

    /// How far the knob in this row is moved, in percent.
    [[nodiscard]] juce::Slider& amountSlider(int row) const;

    [[nodiscard]] int numTargets() const { return static_cast<int>(rows.size()); }

    void resized() override;

    /// Called after each finished change.
    std::function<void()> onEdited;

private:
    struct Target {
        model::InstanceId unit = 0;
        int knob = 0;

        bool operator==(const Target&) const = default;
    };

    class Row;

    void showRows(const std::vector<Target>& targets, std::span<const model::UnitInfo> units);
    void layOutRows();
    void notifyEdited() const;

    model::RigController& rig;
    int modulator;
    juce::Label heading;
    juce::TextButton addButton;
    juce::Label emptyHint;
    juce::Component content;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<Row>> rows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TargetList)
};

} // namespace valtor::ui
