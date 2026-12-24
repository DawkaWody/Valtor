#pragma once

namespace valtor::ui {

/// The DAW's side of the automation slots. Used only on the interface thread.
class AutomationHost {
public:
    AutomationHost() = default;
    virtual ~AutomationHost() = default;
    AutomationHost(const AutomationHost&) = delete;
    AutomationHost& operator=(const AutomationHost&) = delete;
    AutomationHost(AutomationHost&&) = delete;
    AutomationHost& operator=(AutomationHost&&) = delete;

    /// The user takes hold of a knob, so the DAW lets go of it.
    virtual void beginMove(int slot) = 0;

    /// The knob is now at this position, from 0 to 1.
    virtual void move(int slot, float position) = 0;

    virtual void endMove(int slot) = 0;
};

} // namespace valtor::ui
