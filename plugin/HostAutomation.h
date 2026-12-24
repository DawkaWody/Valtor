#pragma once

#include "engine/core/RigPlayer.h"
#include "model/rig/RigController.h"
#include "plugin/AutomationParameter.h"
#include "ui/units/AutomationHost.h"

#include <array>

namespace valtor::plugin {

/// Connects the DAW's fixed list of parameters with the knobs they are assigned to.
class HostAutomation final : public ui::AutomationHost {
public:
    using Slots = std::array<AutomationParameter*, engine::numAutomationSlots>;

    HostAutomation(Slots slotParameters, model::RigController& rigController);

    /// Gives every slot the name and value of its knob. Call it after each
    /// change to the rig that the DAW didn't make. Returns true if names changed.
    bool followRig();

    /// Audio thread. Passes on what the DAW changed.
    void applyTo(engine::RigPlayer& player) const noexcept;

    void beginMove(int slot) override;
    void move(int slot, float position) override;
    void endMove(int slot) override;

private:
    [[nodiscard]] AutomationParameter& parameterFor(int slot) const;

    Slots parameters;
    model::RigController& rig;
};

} // namespace valtor::plugin
