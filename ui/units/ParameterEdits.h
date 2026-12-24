#pragma once

#include "model/rig/RigController.h"
#include "ui/units/AutomationHost.h"

#include <functional>
#include <vector>

namespace valtor::ui {

/// Passes the user's changes to one unit on to the rig, the DAW and the undo
/// history. Every change comes between begin() and end().
class ParameterEdits {
public:
    /// Without a DAW there is no automation host.
    ParameterEdits(
        model::RigController& rigController,
        AutomationHost* automationHost,
        const model::UnitInfo& unit,
        std::function<void()> onFinished
    );

    void begin(int index) const;
    void change(int index, float value) const;
    void end(int index) const;

    /// A change that is complete at once, such as a click on a switch.
    void set(int index, float value) const;

    /// The slot with which a DAW moves the parameter. Negative means none.
    [[nodiscard]] int automationSlot(int index) const;

    [[nodiscard]] const engine::ParameterDescription& description(int index) const;

private:
    model::RigController& rig;
    AutomationHost* automation;
    model::InstanceId unitId;
    const engine::UnitDescription& unitDescription;
    std::vector<int> automationSlots;
    std::function<void()> finished;
};

} // namespace valtor::ui
